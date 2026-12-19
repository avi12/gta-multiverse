# GTA V plugin

`multiverse_gta5.asi` (Script Hook V, story mode only) is a loader that stays
in the game; it swaps in `multiverse_gta5_gameplay.dll`, which drives a scripted
camera from the pose San Andreas publishes on the frame bridge, and releases it
when no new pose arrives for 500 ms or F8 turns it off.

- `host.cc` loader, script loop, F8, swap (change it or `gameplay_api.h` and the
  game needs a restart); `gameplay.cc` each frame, never `WAIT`; `pose_feed`
  the bridge;
  `camera_math` anchor and angles (pure); `scripted_camera` the natives.
- `visit/` the walk into Los Santos and back: `doorstep` (pure), `visit` (the
  natives). A new `Pose::crossings` from the host releases the camera, teleports
  the player to the anchor and draws the doorway back; walking back bumps the
  peer pose's `crossings` and focuses San Andreas.
- `depth/` casts a grid of line tests from the host's camera, 4 ms a frame, and
  shares the distances (`bridge/depth_block.h`); the host draws the picture as
  that surface. Never read the game's depth buffer: hooking Direct3D 12 crashed
  it (`ERR_GFX_STATE`).
- While driven, each frame carries a stamp of the host frame it shows
  (`bridge/stamp/frame_stamp.h`), which `src/capture` reads and covers.
- While driven the HUD is hidden, streaming focus follows the camera and the
  player is frozen, hidden and kept at the doorway, or the ground there is not loaded.
- The log is `multiverse_gta5.log` in that folder too.
- Hot swap: `tools\gta5\build.cmd gameplay` puts the DLL in
  `%LOCALAPPDATA%\gta-multiverse\gta5`, where the loader watches (the game locks
  files in its own folder); never unload the `.asi`, which crashes the game.
- Build `tools\gta5\build.cmd`, test `tools\gta5\test.cmd` (no game, exits
  non-zero). The anchor's Los Santos spot is not yet checked in the game.

## Pose the publisher must write

`bridge::Pose` in the `Side::kHost` channel of `bridge::kRegionName`
(`bridge/region_name.h`). The plugin creates the region and stores its process
id as the peer channel's writer. The publisher is
`plugins/portals/gameplay/bridge/doorway.cc`.

- Axes: San Andreas, metres, x east, y north, z up.
- `camera_position`: offset from the floor of the SA doorway.
- `camera_forward`, `camera_up`: world directions, perpendicular; any length.
  `camera_right` is not read.
- `vertical_fov`: full vertical angle, radians.
- `near_plane`: metres, clamped to 0.05-100.
- `timestamp_ticks`: new on every publish; it is how silence is detected.
- `frame_id`: stamped into the picture. `crossings`, `player_heading`: the walk through.
- `player_position`, `far_plane`: not read.
