# Depth tap

A Rust DLL loaded into GTA V Enhanced that copies each frame's depth to shared
memory (`share.rs` holds the layout) for the doorway to redraw pictures from.

- Never unloaded: it patches the live Direct3D 12 vtable. Call
  `multiverse_depth_stop` before loading a newer copy, newest first, or the
  old one keeps its buffers.
- Its own barriers must never match what `hook.rs` looks for, or it re-enters
  itself and hangs the game's drawing thread.
- No lock is held across a Direct3D call.
- Verify: `cargo test --manifest-path src/depth_tap/Cargo.toml`.
