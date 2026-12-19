// Shapes the game window for the windowed video mode: borderless over the
// whole primary monitor (or a framed window of a fixed size), and never
// steals focus or the mouse cursor while another window is in front.

#ifndef GTA_MULTIVERSE_SRC_SA_WINDOW_WINDOW_BEHAVIOR_H_
#define GTA_MULTIVERSE_SRC_SA_WINDOW_WINDOW_BEHAVIOR_H_

namespace multiverse::sa {

struct WindowOptions {
  // Borderless window covering the primary monitor ("borderless
  // fullscreen"), or a framed window with a title bar.
  bool is_borderless = true;
  // Client size; 0 means the primary monitor's native size.
  int width = 0;
  int height = 0;
  // For unattended test runs: place the window beyond every monitor with no
  // taskbar button and never activate it, so nothing shows on the desktop.
  bool is_offscreen = false;
};

// Must run before WinMain; meant for the windowed video mode. Returns false
// if any hook was skipped.
bool InstallWindowBehavior(const WindowOptions& options);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WINDOW_WINDOW_BEHAVIOR_H_
