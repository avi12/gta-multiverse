//! Watches the game's resource barriers for its finished full-screen depth.

use std::cell::Cell;
use std::ffi::c_void;
use std::sync::atomic::{AtomicPtr, AtomicU64, AtomicUsize, Ordering};
use std::sync::{Mutex, Once, PoisonError};

use windows::Win32::Graphics::Direct3D::D3D_FEATURE_LEVEL_12_0;
use windows::Win32::Graphics::Direct3D12::{
    D3D12_COMMAND_LIST_TYPE_DIRECT, D3D12_RESOURCE_BARRIER, D3D12_RESOURCE_BARRIER_FLAG_NONE,
    D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,
    D3D12_RESOURCE_STATE_DEPTH_WRITE, D3D12_RESOURCE_STATES, D3D12CreateDevice,
    ID3D12CommandAllocator, ID3D12Device, ID3D12GraphicsCommandList, ID3D12Resource,
};
use windows::Win32::Graphics::Dxgi::Common::DXGI_FORMAT_R32G8X24_TYPELESS;
use windows::Win32::System::Memory::{PAGE_PROTECTION_FLAGS, PAGE_READWRITE, VirtualProtect};
use windows::core::Interface as _;

use crate::readback::Slot;
use crate::share::{self, Block, HEIGHT, WIDTH};

type Barrier = unsafe extern "system" fn(*mut c_void, u32, *const D3D12_RESOURCE_BARRIER);

/// Copies still to be overtaken before one is read, so the GPU has done it.
const RING: usize = 6;
/// The narrowest depth image that can be the screen's.
const SCREEN_WIDTH: u64 = 1920;
/// Pixel or compute shaders reading.
const SHADER_READ: i32 = 0xC0;

/// Scene depth runs from 1 at the near plane down to 0 at the sky. Other
/// passes are cleared to 1, or hold next to nothing.
const CLEARED: f32 = 0.999;
/// Points each way that are looked at to tell which pass an image is.
const PROBES: usize = 8;
static ORIGINAL: AtomicPtr<c_void> = AtomicPtr::new(std::ptr::null_mut());
static FRAME_ID: AtomicU64 = AtomicU64::new(0);
/// The widest screen-sized depth seen: smaller images are other passes, and a
/// buffer made for one would overflow with a larger one.
static WIDEST: AtomicU64 = AtomicU64::new(SCREEN_WIDTH);
static COPIES: AtomicUsize = AtomicUsize::new(0);
static SLOTS: [Mutex<Option<Slot>>; RING] = [const { Mutex::new(None) }; RING];

thread_local! {
    static IS_INSIDE: Cell<bool> = const { Cell::new(false) };
}

/// The host frame the game is now drawing for.
pub(crate) fn set_frame(frame_id: u64) {
    FRAME_ID.store(frame_id, Ordering::Release);
}

/// The full-screen depth a barrier says is finished, and its state now.
fn finished(barrier: &D3D12_RESOURCE_BARRIER) -> Option<(&ID3D12Resource, D3D12_RESOURCE_STATES)> {
    let is_whole = barrier.Flags == D3D12_RESOURCE_BARRIER_FLAG_NONE;
    if barrier.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION || !is_whole {
        return None;
    }
    // SAFETY: the type says the union holds a transition.
    let change = unsafe { &barrier.Anonymous.Transition };
    let is_read_next = change.StateBefore == D3D12_RESOURCE_STATE_DEPTH_WRITE
        && change.StateAfter.0 & SHADER_READ != 0;
    if !is_read_next {
        return None;
    }
    let resource = change.pResource.as_ref()?;
    // SAFETY: a resource named by a barrier is alive while it is recorded.
    let desc = unsafe { resource.GetDesc() };
    let is_screen = desc.Width >= WIDEST.fetch_max(desc.Width, Ordering::Relaxed)
        && desc.Format == DXGI_FORMAT_R32G8X24_TYPELESS
        && desc.Flags.0 & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL.0 != 0;
    is_screen.then_some((resource, change.StateAfter))
}

/// Whether an image reads as the scene's own depth.
fn is_scene(sample: &dyn Fn(usize, usize) -> f32) -> bool {
    let mut filled = 0;
    for index in 0..PROBES * PROBES {
        let x = (index % PROBES) * WIDTH / PROBES + WIDTH / PROBES / 2;
        let y = (index / PROBES) * HEIGHT / PROBES + HEIGHT / PROBES / 2;
        let depth = sample(x, y);
        if depth >= CLEARED {
            return false;
        }
        filled += usize::from(depth > 0.0);
    }
    filled >= PROBES * PROBES / 4
}

/// Publishes the oldest copy, then records the new one in its place.
fn take(
    block: &Block,
    list: &ID3D12GraphicsCommandList,
    source: &ID3D12Resource,
    state: D3D12_RESOURCE_STATES,
) {
    let turn = COPIES.fetch_add(1, Ordering::Relaxed);
    let Some(cell) = SLOTS.get(turn % RING) else {
        return;
    };
    // Taken out, so that no lock is held across the calls into Direct3D.
    let slot = cell.lock().unwrap_or_else(PoisonError::into_inner).take();
    if let Some(slot) = &slot {
        slot.read(WIDTH, HEIGHT, |sample| {
            let is_drawn = is_scene(&sample);
            if is_drawn {
                block.publish(slot.frame_id, sample);
            }
        });
    }
    let slot = slot
        .filter(|slot| slot.fits(source))
        .or_else(|| Slot::new(source).ok().flatten());
    let Some(mut slot) = slot else {
        return;
    };
    slot.frame_id = FRAME_ID.load(Ordering::Acquire);
    slot.record(list, source, state);
    *cell.lock().unwrap_or_else(PoisonError::into_inner) = Some(slot);
}

unsafe extern "system" fn hooked(
    list: *mut c_void,
    count: u32,
    barriers: *const D3D12_RESOURCE_BARRIER,
) {
    // SAFETY: stored from the vtable slot this replaced, before replacing it.
    let original =
        unsafe { std::mem::transmute::<*mut c_void, Barrier>(ORIGINAL.load(Ordering::Acquire)) };
    // SAFETY: the game's own arguments, unchanged.
    unsafe { original(list, count, barriers) };
    let is_nested = IS_INSIDE.replace(true);
    if is_nested {
        return;
    }
    let length = usize::try_from(count).unwrap_or_default();
    if let Some(Ok(block)) = BLOCK.get()
        && !barriers.is_null()
    {
        // SAFETY: the game passes `count` barriers to this call.
        let barriers = unsafe { std::slice::from_raw_parts(barriers, length) };
        // SAFETY: the game's live command list, borrowed for this call.
        let list = unsafe { ID3D12GraphicsCommandList::from_raw_borrowed(&list) };
        if let Some(list) = list {
            for (source, state) in barriers.iter().filter_map(finished) {
                take(block, list, source, state);
            }
        }
    }
    IS_INSIDE.set(false);
}

static BLOCK: std::sync::OnceLock<windows::core::Result<&'static Block>> =
    std::sync::OnceLock::new();

fn patch() -> windows::core::Result<()> {
    let mut device: Option<ID3D12Device> = None;
    // SAFETY: plain creation calls with valid out parameters.
    unsafe { D3D12CreateDevice(None, D3D_FEATURE_LEVEL_12_0, &raw mut device)? };
    let Some(device) = device else {
        return Ok(());
    };
    // SAFETY: as above.
    let allocator: ID3D12CommandAllocator =
        unsafe { device.CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT)? };
    // SAFETY: as above.
    let list: ID3D12GraphicsCommandList =
        unsafe { device.CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, &allocator, None)? };
    let slot = (&raw const list.vtable().ResourceBarrier)
        .cast::<*mut c_void>()
        .cast_mut();
    let mut old = PAGE_PROTECTION_FLAGS::default();
    // SAFETY: one pointer inside the loaded Direct3D 12 vtable.
    unsafe {
        VirtualProtect(
            slot.cast(),
            size_of::<usize>(),
            PAGE_READWRITE,
            &raw mut old,
        )?;
    };
    // SAFETY: readable, aligned and now writable.
    ORIGINAL.store(unsafe { slot.read() }, Ordering::Release);
    #[expect(clippy::as_conversions, reason = "a vtable slot holds a bare pointer")]
    let replacement = hooked as *mut c_void;
    // SAFETY: as above; an aligned pointer write is seen whole.
    unsafe { slot.write(replacement) };
    // SAFETY: restores the protection just changed.
    unsafe { VirtualProtect(slot.cast(), size_of::<usize>(), old, &raw mut old)? };
    Ok(())
}

/// Installs the hook, once.
pub(crate) fn start() -> bool {
    static ONCE: Once = Once::new();
    let mut is_started = BLOCK.get().is_some();
    ONCE.call_once(|| {
        is_started = BLOCK.get_or_init(share::open).is_ok() && patch().is_ok();
    });
    is_started
}
