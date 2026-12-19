// multiverse_quickstart.asi: launching GTA San Andreas drops the player
// straight into free roam as CJ on Grove Street (milestone 1 of
// gta-multiverse).

#include <windows.h>

#include <cstdio>
#include <iterator>

#include "core/files/log.h"
#include "core/files/paths.h"
#include "plugins/quickstart/options.h"
#include "sa/boot/boot_flow.h"
#include "sa/boot/prologue_skip.h"
#include "sa/boot/single_instance.h"
#include "sa/boot/user_files.h"
#include "sa/hooks/startup.h"
#include "sa/input/latched_keys.h"
#include "sa/window/display_setup.h"
#include "sa/window/frame_limiter.h"
#include "sa/window/window_behavior.h"

#ifdef MULTIVERSE_TEST_HARNESS
#include "sa/testing/test_harness.h"
#endif

namespace multiverse::quickstart {
namespace {

constexpr wchar_t kLogFile[] = L"multiverse_quickstart.log";
constexpr wchar_t kIniFile[] = L"multiverse_quickstart.ini";
constexpr wchar_t kUserFilesFolder[] = L"multiverse_user_files";
[[maybe_unused]] constexpr wchar_t kCaptureFolder[] = L"multiverse_captures";

#ifdef MULTIVERSE_TEST_HARNESS
// [TestHarness] ClockHour=<0-23>, Vantage=<x>,<y>,<z>[,<heading degrees>],
// MenuPage=<eMenuPage>.
sa::TestHarnessOptions LoadHarnessOptions(
    const std::filesystem::path& plugins) {
  const auto ini = plugins / kIniFile;
  sa::TestHarnessOptions options{.capture_folder = plugins / kCaptureFolder};
  options.clock_hour = static_cast<int>(
      GetPrivateProfileIntW(L"TestHarness", L"ClockHour", -1, ini.c_str()));
  options.menu_page = static_cast<int>(
      GetPrivateProfileIntW(L"TestHarness", L"MenuPage", -1, ini.c_str()));
  wchar_t text[64] = {};
  GetPrivateProfileStringW(L"TestHarness", L"Vantage", L"", text,
                           static_cast<DWORD>(std::size(text)), ini.c_str());
  sa::Vector3 position = {};
  float heading = 0.0f;
  const bool has_vantage = swscanf_s(text, L"%f,%f,%f,%f", &position.x,
                                     &position.y, &position.z, &heading) >= 3;
  if (has_vantage) {
    options.vantage = position;
    options.vantage_heading = heading;
  }
  return options;
}
#endif

// VC3inSA opens its game picker on F9 and then polls these keys' "pressed
// since last asked" bit (vc3insa.asi 0x10009560, disasm).
constexpr int kVc3InSaPickerKey = VK_F9;

// Runs `install` when `enabled`; a disabled feature counts as installed.
template <typename Install>
bool InstallIf(bool is_enabled, Install install) {
  return !is_enabled || install();
}

void Install() {
  const auto plugins = core::PluginDirectory();
  core::InitLog(plugins / kLogFile);
  const Options options = LoadOptions(plugins / kIniFile);
  core::Log("multiverse_quickstart: installing");
  core::Log("single instance: %d",
            static_cast<int>(sa::RelaxSingleInstance(false)));
  const bool has_user_files =
      InstallIf(options.should_redirect_user_files, [&] {
        return sa::InstallUserFilesRedirect(plugins / kUserFilesFolder);
      });
  const bool has_display = sa::InstallDisplaySetup(options.display);
  core::Log("clean exit: %d", static_cast<int>(sa::InstallCleanExit()));
  const bool has_window = InstallIf(
      options.display.is_windowed && options.should_manage_window, [&] {
        return sa::InstallWindowBehavior(options.window);
      });
  const bool has_movies = InstallIf(options.should_skip_movies, sa::SkipMovies);
  const bool has_menu =
      InstallIf(options.should_skip_main_menu, sa::SkipMainMenu);
  const bool has_prologue =
      InstallIf(options.should_skip_prologue, sa::InstallPrologueSkip);
  const bool has_frame_limit = InstallIf(options.frame_limit != 0, [&] {
    return sa::InstallFrameLimiter(options.frame_limit);
  });
  const bool has_picker_keys =
      InstallIf(options.should_clear_keys_for_picker, [] {
        return sa::ClearLatchedKeysOnPress(
            kVc3InSaPickerKey,
            {VK_ESCAPE, VK_RETURN, VK_SPACE, VK_LBUTTON, VK_LEFT, VK_RIGHT});
      });
#ifdef MULTIVERSE_TEST_HARNESS
  sa::InstallTestHarness(LoadHarnessOptions(plugins));
#endif
  core::Log(
      "installed: user_files=%d display=%d window=%d movies=%d menu=%d "
      "prologue=%d frame_limit=%d picker_keys=%d",
      static_cast<int>(has_user_files), static_cast<int>(has_display),
      static_cast<int>(has_window), static_cast<int>(has_movies),
      static_cast<int>(has_menu), static_cast<int>(has_prologue),
      static_cast<int>(has_frame_limit), static_cast<int>(has_picker_keys));
}

}  // namespace
}  // namespace multiverse::quickstart

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  if (is_attaching) {
    DisableThreadLibraryCalls(module);
    multiverse::quickstart::Install();
  }
  return TRUE;
}
