// Feature switches read from scripts\multiverse_quickstart.ini. Every
// switch defaults to on; set it to 0 to keep the game's own behaviour.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_

#include <filesystem>

#include "sa/display_setup.h"
#include "sa/window_behavior.h"

namespace multiverse::quickstart {

struct Options {
  bool redirect_user_files = true;
  sa::DisplayOptions display;
  // Windowed mode only: borderless over the primary monitor (or framed),
  // never taking the cursor while another window is in front.
  bool manage_window = true;
  sa::WindowOptions window;
  bool skip_movies = true;
  bool skip_main_menu = true;
  bool skip_prologue = true;
};

// Reads `ini` ([Quickstart] section); missing keys keep their defaults.
Options LoadOptions(const std::filesystem::path& ini);

}  // namespace multiverse::quickstart

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_QUICKSTART_OPTIONS_H_
