#include "plugins/quickstart/options.h"

#include <windows.h>

namespace multiverse::quickstart {
namespace {

constexpr wchar_t kSection[] = L"Quickstart";

bool ReadSwitch(const std::filesystem::path& ini, const wchar_t* key,
                bool is_on_by_default) {
  return GetPrivateProfileIntW(kSection, key, is_on_by_default ? 1 : 0,
                               ini.c_str()) != 0;
}

}  // namespace

Options LoadOptions(const std::filesystem::path& ini) {
  Options options;
  options.should_redirect_user_files =
      ReadSwitch(ini, L"RedirectUserFiles", options.should_redirect_user_files);
  options.display.is_windowed =
      ReadSwitch(ini, L"Windowed", options.display.is_windowed);
  options.display.should_skip_device_dialog = ReadSwitch(
      ini, L"SkipDeviceDialog", options.display.should_skip_device_dialog);
  options.display.should_keep_running_unfocused =
      ReadSwitch(ini, L"KeepRunningUnfocused",
                 options.display.should_keep_running_unfocused);
  options.should_manage_window =
      ReadSwitch(ini, L"ManageWindow", options.should_manage_window);
  options.window.is_borderless =
      ReadSwitch(ini, L"Borderless", options.window.is_borderless);
  options.window.width = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"WindowWidth", options.window.width, ini.c_str()));
  options.window.height = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"WindowHeight", options.window.height, ini.c_str()));
  options.window.is_offscreen =
      ReadSwitch(ini, L"OffscreenWindow", options.window.is_offscreen);
  options.should_skip_movies =
      ReadSwitch(ini, L"SkipMovies", options.should_skip_movies);
  options.should_skip_main_menu =
      ReadSwitch(ini, L"SkipMainMenu", options.should_skip_main_menu);
  options.should_skip_prologue =
      ReadSwitch(ini, L"SkipPrologue", options.should_skip_prologue);
  options.frame_limit = static_cast<int>(GetPrivateProfileIntW(
      kSection, L"FrameLimit", options.frame_limit, ini.c_str()));
  options.should_clear_keys_for_picker = ReadSwitch(
      ini, L"ClearKeysForVcPicker", options.should_clear_keys_for_picker);
  return options;
}

}  // namespace multiverse::quickstart
