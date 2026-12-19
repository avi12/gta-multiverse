//! The shared memory the depth goes out through, and its layout.

use std::sync::atomic::{AtomicU32, AtomicU64, Ordering, fence};

use windows::Win32::Foundation::INVALID_HANDLE_VALUE;
use windows::Win32::System::Memory::{
    CreateFileMappingW, FILE_MAP_ALL_ACCESS, MapViewOfFile, PAGE_READWRITE,
};
use windows::core::{Result, w};

/// Columns of the shared depth image.
pub const WIDTH: usize = 480;
/// Rows of the shared depth image.
pub const HEIGHT: usize = 270;

/// The shared block. `sequence` is odd while a frame is being written.
#[repr(C)]
pub struct Block {
    sequence: AtomicU32,
    size: AtomicU32,
    frame_id: AtomicU64,
    depth: [AtomicU32; WIDTH * HEIGHT],
}

impl Block {
    /// Writes one frame: `sample` gives the depth at a column and row.
    pub fn publish(&self, frame_id: u64, sample: impl Fn(usize, usize) -> f32) {
        self.sequence.fetch_add(1, Ordering::Relaxed);
        fence(Ordering::Release);
        let size = u32::try_from(WIDTH << 16 | HEIGHT).unwrap_or_default();
        self.size.store(size, Ordering::Relaxed);
        self.frame_id.store(frame_id, Ordering::Relaxed);
        for (index, cell) in self.depth.iter().enumerate() {
            cell.store(
                sample(index % WIDTH, index / WIDTH).to_bits(),
                Ordering::Relaxed,
            );
        }
        self.sequence.fetch_add(1, Ordering::Release);
    }

    /// The frame last written and how many writes it took, for tests.
    pub fn last(&self) -> (u64, u32) {
        let sequence = self.sequence.load(Ordering::Acquire);
        (self.frame_id.load(Ordering::Relaxed), sequence)
    }
}

/// Maps the block, creating it if nobody has. It stays for the process's life.
pub fn open() -> Result<&'static Block> {
    let bytes = u32::try_from(size_of::<Block>()).unwrap_or_default();
    // SAFETY: a new page-file mapping of the block's size, under our own name.
    let mapping = unsafe {
        CreateFileMappingW(
            INVALID_HANDLE_VALUE,
            None,
            PAGE_READWRITE,
            0,
            bytes,
            w!("Local\\gta_multiverse_depth_v3"),
        )?
    };
    // SAFETY: the mapping is valid and at least the block's size.
    let view = unsafe { MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, 0) };
    let block = view.Value.cast::<Block>();
    // SAFETY: page aligned, zeroed memory is a valid `Block` of atomics, and the
    // view is never unmapped.
    unsafe { block.as_ref() }.ok_or_else(windows::core::Error::from_thread)
}
