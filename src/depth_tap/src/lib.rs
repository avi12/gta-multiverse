//! Loaded into GTA V Enhanced: shares each frame's depth with San Andreas.

mod hook;
mod readback;
mod report;
pub mod share;

/// Starts watching, once, and notes the host frame now being drawn. The DLL
/// must never be unloaded after the first call.
#[unsafe(no_mangle)]
pub extern "system" fn multiverse_depth_frame(frame_id: u64) -> bool {
    hook::set_frame(frame_id);
    hook::start()
}

/// Stops watching and frees the buffers, before a newer copy takes over.
#[unsafe(no_mangle)]
pub extern "system" fn multiverse_depth_stop() -> bool {
    hook::stop()
}
