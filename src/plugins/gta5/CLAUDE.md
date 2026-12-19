# GTA V plugin

`multiverse_gta5.asi` (Script Hook V, story mode only). It drives a scripted
camera from the pose San Andreas publishes on the frame bridge, and releases it
when no new pose arrives for 500 ms or F8 turns it off.

- `probe.cc` entry, script loop, F8, player log; `pose_feed` the bridge;
  `camera_math` anchor and angles (pure); `scripted_camera` the natives.
- While driven the HUD is hidden, streaming focus follows the camera and the
  player is frozen.
- The log is `multiverse_gta5.log` beside the plugin.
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
- `player_*`, `far_plane`, `frame_id`: not read.
