# Frame bridge

Exchanges camera/player pose and rendered pictures between the 32-bit D3D9
host (San Andreas) and a 64-bit D3D12 peer (GTA V Enhanced).

- `protocol.h` shared-memory layout; `channel` pose seqlock and picture triple
  buffer; `shared_region` mapping and events; `d3d9_transfer`, `d3d12_transfer`
  picture copies.
- `scenery/` the shape of the peer's street, its own mapping: measured by
  `plugins/gta5/scenery`, drawn by `portal` so late pictures stay right.
- `region_name.h` the name both games meet under; San Andreas' end of it is
  `plugins/portals/gameplay/bridge`, which never creates the region.
- Pictures go through CPU memory: a plain (non-Ex) D3D9 device cannot create
  shared textures (`D3DERR_INVALIDCALL`; the test prints it).
- Any layout change bumps `kVersion` and keeps the `static_assert`s; fields are
  fixed-width, so x86 and x64 agree.
- One writer and one reader per channel. The peer's data is untrusted: check
  `PictureInfo` sizes before copying (the transfers assume their own size).
- `D3d9Transfer` holds default-pool resources: destroy it before a device reset.
- Verify: `tools\bridge_test\run.cmd` (builds both bitnesses, no window, exits
  non-zero on failure, prints timings).
