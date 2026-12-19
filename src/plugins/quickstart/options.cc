#include "plugins/quickstart/options.h"

#include <windows.h>

namespace multiverse::quickstart {
namespace {

constexpr wchar_t kSection[] = L"Quickstart";

bool ReadSwitch(const std::filesystem::path& ini, const wchar_t* key,
                bool fallback) {
  return GetPrivateProfileIntW(kSection, key, fallback ? 1 : 0, ini.c_str()) !=
         0;
}

}  // namespace

Options LoadOptions(const std::filesystem::path& ini) {
  Options options;
  options.redirect_user_files =
      ReadSwitch(ini, L"RedirectUserFiles", options.redirect_user_files);
  options.display.windowed =
      ReadSwitch(ini, L"Windowed", options.display.windowed);
  options.display.skip_device_dialog =
      ReadSwitch(ini, L"SkipDeviceDialog", options.display.skip_device_dialog);
  options.display.keep_running_unfocused = ReadSwitch(
      ini, L"KeepRunningUnfocused", options.display.keep_running_unfocused);
  options.manage_window =
      ReadSwitch(ini, L"ManageWindow", options.manage_window);
  options.window.borderless =
      ReadSwitch(ini, L"Borderless", options.window.borderless);
  options.window.width = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"WindowWidth", options.window.width, ini.c_str()));
  options.window.height = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"WindowHeight", options.window.height, ini.c_str()));
  options.window.offscreen =
      ReadSwitch(ini, L"OffscreenWindow", options.window.offscreen);
  options.skip_movies = ReadSwitch(ini, L"SkipMovies", options.skip_movies);
  options.skip_main_menu =
      ReadSwitch(ini, L"SkipMainMenu", options.skip_main_menu);
  options.skip_prologue =
      ReadSwitch(ini, L"SkipPrologue", options.skip_prologue);
  options.frame_limit = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"FrameLimit", options.frame_limit, ini.c_str()));
  options.clear_keys_for_picker =
      ReadSwitch(ini, L"ClearKeysForVcPicker", options.clear_keys_for_picker);
  return options;
}

}  // namespace multiverse::quickstart
