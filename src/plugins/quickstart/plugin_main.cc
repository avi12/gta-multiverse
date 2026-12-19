// multiverse_quickstart.asi: launching GTA San Andreas drops the player
// straight into free roam as CJ on Grove Street (milestone 1 of
// gta-multiverse).

#include <windows.h>

#include <cstdio>
#include <iterator>

#include "core/log.h"
#include "core/paths.h"
#include "plugins/quickstart/options.h"
#include "sa/boot_flow.h"
#include "sa/display_setup.h"
#include "sa/frame_limiter.h"
#include "sa/latched_keys.h"
#include "sa/prologue_skip.h"
#include "sa/user_files.h"
#include "sa/window_behavior.h"

#ifdef MULTIVERSE_TEST_HARNESS
#include "sa/test_harness.h"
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
  sa::Vector3 at = {};
  float heading = 0.0f;
  if (swscanf_s(text, L"%f,%f,%f,%f", &at.x, &at.y, &at.z, &heading) >= 3) {
    options.vantage = at;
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
bool InstallIf(bool enabled, Install install) {
  return !enabled || install();
}

void Install() {
  const auto plugins = core::PluginDirectory();
  core::InitLog(plugins / kLogFile);
  const Options options = LoadOptions(plugins / kIniFile);
  core::Log("multiverse_quickstart: installing");
  const bool user_files = InstallIf(options.redirect_user_files, [&] {
    return sa::InstallUserFilesRedirect(plugins / kUserFilesFolder);
  });
  const bool display = sa::InstallDisplaySetup(options.display);
  const bool window =
      InstallIf(options.display.windowed && options.manage_window,
                [&] { return sa::InstallWindowBehavior(options.window); });
  const bool movies = InstallIf(options.skip_movies, sa::SkipMovies);
  const bool menu = InstallIf(options.skip_main_menu, sa::SkipMainMenu);
  const bool prologue =
      InstallIf(options.skip_prologue, sa::InstallPrologueSkip);
  const bool frame_limit = InstallIf(options.frame_limit != 0, [&] {
    return sa::InstallFrameLimiter(options.frame_limit);
  });
  const bool picker_keys = InstallIf(options.clear_keys_for_picker, [] {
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
      user_files, display, window, movies, menu, prologue, frame_limit,
      picker_keys);
}

}  // namespace
}  // namespace multiverse::quickstart

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID /*reserved*/) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    multiverse::quickstart::Install();
  }
  return TRUE;
}
