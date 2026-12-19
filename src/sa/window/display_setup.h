// Starts the game without the "Device Selection" dialog, optionally in a
// window, and optionally keeps it running (no pause menu) when it loses
// focus.

#ifndef GTA_MULTIVERSE_SRC_SA_WINDOW_DISPLAY_SETUP_H_
#define GTA_MULTIVERSE_SRC_SA_WINDOW_DISPLAY_SETUP_H_

namespace multiverse::sa {

struct DisplayOptions {
  // Use RenderWare's windowed video mode instead of the saved (or 800x600)
  // fullscreen mode.
  bool is_windowed = true;
  // Never show the "Device Selection" dialog (multi-adapter machines).
  // Implied by `windowed`.
  bool should_skip_device_dialog = true;
  // Do not open the pause menu when another window takes focus.
  bool should_keep_running_unfocused = true;
};

// Must run before WinMain. Returns false if any patch was skipped.
bool InstallDisplaySetup(const DisplayOptions& options);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WINDOW_DISPLAY_SETUP_H_
