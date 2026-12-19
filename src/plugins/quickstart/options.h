// Feature switches read from scripts\multiverse_quickstart.ini. Every
// switch defaults to on; set it to 0 to keep the game's own behaviour.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_

#include <filesystem>

#include "sa/window/display_setup.h"
#include "sa/window/frame_limiter.h"
#include "sa/window/window_behavior.h"

namespace multiverse::quickstart {

struct Options {
  bool should_redirect_user_files = true;
  sa::DisplayOptions display;
  // Windowed mode only: borderless over the primary monitor (or framed),
  // never taking the cursor while another window is in front.
  bool should_manage_window = true;
  sa::WindowOptions window;
  bool should_skip_movies = true;
  bool should_skip_main_menu = true;
  bool should_skip_prologue = true;
  // Frame cap; sa::kMonitorRefreshRate (-1) = the monitor's refresh rate,
  // 0 = the game's own behaviour.
  int frame_limit = sa::kMonitorRefreshRate;
  // Forget stale Esc/Enter/... presses when VC3inSA's picker key goes down,
  // so the picker does not close the moment it opens.
  bool should_clear_keys_for_picker = true;
};

// Reads `ini` ([Quickstart] section); missing keys keep their defaults.
Options LoadOptions(const std::filesystem::path& ini);

}  // namespace multiverse::quickstart

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_
