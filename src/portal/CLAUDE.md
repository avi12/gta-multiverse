# src/portal: a guest world and its doorway

The `multiverse_portal` static library: runs a guest engine on the host's
Direct3D 9 device and draws the doorway into it.

| Where | What |
| --- | --- |
| `guest_world.*` | one guest engine: load, step, capture, stop |
| `portal_math.*` | doorway geometry, carrying a player across, guest cameras |
| `portal_renderer.*` | the stencilled doorway and the full-screen view |
| `picture_lag.*` | how many frames a guest's doorway picture lags |

## Contracts and traps

- `GuestWorld::Live` and `Exports` are handed across a gameplay swap: changing
  them needs `kHandoverVersion` bumped
  (`plugins/portals/gameplay/swap/handover.cc`).
- `portal_math.cc` and `portal_renderer.cc` are compiled into both guest
  engines too: they may not depend on the other files here.

## Verify

`tools\build.cmd x86-release`, `engines\build.cmd re3` and `revc`, and
`bun run lint`. `portal_preview <out> <guest.dll> <game dir>` draws doorways
off screen to BMP files.
