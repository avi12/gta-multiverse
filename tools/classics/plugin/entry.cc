// multiverse_remix.asi, loaded by the Ultimate ASI Loader in the RTX copies of
// GTA III and Vice City.
#include <windows.h>

#include <thread>

#include "live_config.h"
#include "test_mode.h"

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_loading = reason == DLL_PROCESS_ATTACH;
  if (!is_loading) {
    return TRUE;
  }

  DisableThreadLibraryCalls(module);
  std::thread(classics::WatchConfig).detach();
  if (classics::IsTestRun()) {
    classics::PrepareTestRun();
    std::thread(classics::DriveTestRun).detach();
  }

  return TRUE;
}
