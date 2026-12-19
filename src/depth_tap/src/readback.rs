//! A ring of CPU-readable buffers the game's own command lists copy depth into.

use std::mem::ManuallyDrop;

use windows::Win32::Graphics::Direct3D12::{
    D3D12_HEAP_FLAG_NONE, D3D12_HEAP_PROPERTIES, D3D12_HEAP_TYPE_READBACK,
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT, D3D12_RESOURCE_BARRIER, D3D12_RESOURCE_BARRIER_0,
    D3D12_RESOURCE_BARRIER_FLAG_NONE, D3D12_RESOURCE_BARRIER_TYPE_TRANSITION, D3D12_RESOURCE_DESC,
    D3D12_RESOURCE_DIMENSION_BUFFER, D3D12_RESOURCE_STATE_COPY_DEST,
    D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATES, D3D12_RESOURCE_TRANSITION_BARRIER,
    D3D12_TEXTURE_COPY_LOCATION, D3D12_TEXTURE_COPY_LOCATION_0,
    D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
    D3D12_TEXTURE_LAYOUT_ROW_MAJOR, ID3D12Device, ID3D12GraphicsCommandList, ID3D12Resource,
};
use windows::Win32::Graphics::Dxgi::Common::DXGI_SAMPLE_DESC;
use windows::core::Result;

/// One buffer and the frame whose depth was last recorded into it.
pub(crate) struct Slot {
    buffer: ID3D12Resource,
    footprint: D3D12_PLACED_SUBRESOURCE_FOOTPRINT,
    bytes: usize,
    pub(crate) frame_id: u64,
    /// The address of the image copied, to tell them apart in the log.
    pub(crate) source: usize,
}

fn transition(
    resource: &ID3D12Resource,
    before: D3D12_RESOURCE_STATES,
    after: D3D12_RESOURCE_STATES,
) -> D3D12_RESOURCE_BARRIER {
    D3D12_RESOURCE_BARRIER {
        Type: D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        Flags: D3D12_RESOURCE_BARRIER_FLAG_NONE,
        Anonymous: D3D12_RESOURCE_BARRIER_0 {
            Transition: ManuallyDrop::new(D3D12_RESOURCE_TRANSITION_BARRIER {
                // SAFETY: a borrow without a reference count, never dropped.
                pResource: unsafe { std::mem::transmute_copy(resource) },
                Subresource: 0,
                StateBefore: before,
                StateAfter: after,
            }),
        },
    }
}

impl Slot {
    /// A buffer that fits the first subresource of `source`.
    pub(crate) fn new(source: &ID3D12Resource) -> Result<Option<Self>> {
        let mut device: Option<ID3D12Device> = None;
        // SAFETY: valid out parameter.
        unsafe { source.GetDevice(&raw mut device)? };
        let Some(device) = device else {
            return Ok(None);
        };
        // SAFETY: the resource is alive.
        let desc = unsafe { source.GetDesc() };
        let mut footprint = D3D12_PLACED_SUBRESOURCE_FOOTPRINT::default();
        let mut total = 0_u64;
        // SAFETY: one subresource, with matching out parameters.
        unsafe {
            device.GetCopyableFootprints(
                &raw const desc,
                0,
                1,
                0,
                Some(&raw mut footprint),
                None,
                None,
                Some(&raw mut total),
            );
        }
        let heap = D3D12_HEAP_PROPERTIES {
            Type: D3D12_HEAP_TYPE_READBACK,
            ..Default::default()
        };
        let buffer_desc = D3D12_RESOURCE_DESC {
            Dimension: D3D12_RESOURCE_DIMENSION_BUFFER,
            Width: total,
            Height: 1,
            DepthOrArraySize: 1,
            MipLevels: 1,
            SampleDesc: DXGI_SAMPLE_DESC {
                Count: 1,
                Quality: 0,
            },
            Layout: D3D12_TEXTURE_LAYOUT_ROW_MAJOR,
            ..Default::default()
        };
        let mut buffer: Option<ID3D12Resource> = None;
        // SAFETY: a plain readback buffer with valid descriptions.
        unsafe {
            device.CreateCommittedResource(
                &raw const heap,
                D3D12_HEAP_FLAG_NONE,
                &raw const buffer_desc,
                D3D12_RESOURCE_STATE_COPY_DEST,
                None,
                &raw mut buffer,
            )?;
        }
        Ok(buffer.map(|buffer| Self {
            buffer,
            footprint,
            bytes: usize::try_from(total).unwrap_or_default(),
            frame_id: 0,
            source: 0,
        }))
    }

    /// Whether this buffer was made for images of `source`'s size.
    pub(crate) fn fits(&self, source: &ID3D12Resource) -> bool {
        // SAFETY: the resource is alive.
        let desc = unsafe { source.GetDesc() };
        let size = self.footprint.Footprint;
        u64::from(size.Width) == desc.Width && size.Height == desc.Height
    }

    /// Records a copy of `source`, which is in `state`, onto `list`.
    pub(crate) fn record(
        &self,
        list: &ID3D12GraphicsCommandList,
        source: &ID3D12Resource,
        state: D3D12_RESOURCE_STATES,
    ) {
        let to = D3D12_TEXTURE_COPY_LOCATION {
            // SAFETY: borrowed for the call only.
            pResource: unsafe { std::mem::transmute_copy(&self.buffer) },
            Type: D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT,
            Anonymous: D3D12_TEXTURE_COPY_LOCATION_0 {
                PlacedFootprint: self.footprint,
            },
        };
        let from = D3D12_TEXTURE_COPY_LOCATION {
            // SAFETY: borrowed for the call only.
            pResource: unsafe { std::mem::transmute_copy(source) },
            Type: D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX,
            Anonymous: D3D12_TEXTURE_COPY_LOCATION_0 {
                SubresourceIndex: 0,
            },
        };
        let is_source = state == D3D12_RESOURCE_STATE_COPY_SOURCE;
        // SAFETY: the list is recording and the source is in `state`.
        unsafe {
            if !is_source {
                list.ResourceBarrier(&[transition(
                    source,
                    state,
                    D3D12_RESOURCE_STATE_COPY_SOURCE,
                )]);
            }
            list.CopyTextureRegion(&raw const to, 0, 0, 0, &raw const from, None);
            if !is_source {
                list.ResourceBarrier(&[transition(
                    source,
                    D3D12_RESOURCE_STATE_COPY_SOURCE,
                    state,
                )]);
            }
        }
    }

    /// Hands `read` the depth last copied, as a sampler over `width`, `height`.
    pub(crate) fn read(
        &self,
        width: usize,
        height: usize,
        read: impl FnOnce(&dyn Fn(usize, usize) -> f32),
    ) {
        let mut data = std::ptr::null_mut();
        // SAFETY: a readback buffer can be mapped.
        if unsafe { self.buffer.Map(0, None, Some(&raw mut data)) }.is_err() {
            return;
        }
        // SAFETY: the mapping holds `bytes` bytes until `Unmap`.
        let pixels = unsafe { std::slice::from_raw_parts(data.cast::<u8>(), self.bytes) };
        let size = self.footprint.Footprint;
        let columns = usize::try_from(size.Width).unwrap_or_default();
        let rows = usize::try_from(size.Height).unwrap_or_default();
        let pitch = usize::try_from(size.RowPitch).unwrap_or_default();
        read(&|x, y| {
            let offset = (y * rows / height) * pitch + (x * columns / width) * size_of::<f32>();
            let texel = pixels.get(offset..).and_then(<[u8]>::first_chunk);
            texel.map_or(0.0, |texel| f32::from_le_bytes(*texel))
        });
        // SAFETY: mapped above; nothing borrows `pixels` past here.
        unsafe { self.buffer.Unmap(0, None) };
    }
}
