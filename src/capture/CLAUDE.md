# Window capture helper

An x64 program that captures one window (Windows Graphics Capture), scales its
client area on the GPU to at most 1920x1080 BGRX and publishes it as the
bridge peer's picture (`src/bridge`).

`multiverse_capture [--pid N | --exe NAME] [--name REGION] [--wait SECONDS] [--pose-delay MS]`

- Defaults: `GTA5_Enhanced.exe`, region `bridge::kRegionName`, 30 s.
- Exits 0 when the target's process exits, 1 on failure (see `capture.log`
  beside the executable). A replaced window of a living process is followed.
- It is the peer channel's only writer: do not run it beside another one.
- `answered_frame_id` is the host frame the game's plugin reported in the peer
  pose's `frame_id`, `--pose-delay` ms before the capture (33 ms by default,
  about two frames; not yet measured against the game). 0 while the plugin
  shows none or is absent. The helper writes no pose.
- The last picture goes out again after 1 s of an unchanged window.
- On an HDR display it captures FP16 and tone maps to SDR (`hdr/`); toggling
  HDR or moving the window to another display needs a new capture (a resize or
  restart does not re-read it).
- A minimised window delivers no frames.
- Verify: `tools\capture\build.cmd test` (off-screen Direct3D window of its
  own, no sound; exits non-zero on failure; prints fps and latency).
