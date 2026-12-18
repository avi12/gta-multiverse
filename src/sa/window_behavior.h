// Makes the game a polite windowed app: a fixed-size window that never
// steals focus, moves the mouse cursor or confines it.

#ifndef GTA_MULTIVERSE_SRC_SA_WINDOW_BEHAVIOR_H_
#define GTA_MULTIVERSE_SRC_SA_WINDOW_BEHAVIOR_H_

namespace multiverse::sa {

struct WindowOptions {
  int width = 800;
  int height = 600;
  // For unattended test runs: place the window far off-screen with no
  // taskbar button, so nothing shows on the user's desktop.
  bool offscreen = false;
};

// Must run before WinMain; meant for the windowed video mode. Returns false
// if any import hook was skipped.
bool InstallPoliteWindow(const WindowOptions& options);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WINDOW_BEHAVIOR_H_
