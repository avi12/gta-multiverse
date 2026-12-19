// Wraps WinMain's "is the game already running?" check.

#include "sa/boot/single_instance.h"

#include <windows.h>

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr wchar_t kGameTitle[] = L"GTA: San Andreas";

using IsAlreadyRunningFn = int(__cdecl*)();

core::Address original = 0;
bool is_live_copy_allowed = false;

bool IsAlive(DWORD process_id) {
  void* const process =
      OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
  if (!process) {
    return false;
  }
  DWORD exit_code = 0;
  const bool is_alive = GetExitCodeProcess(process, &exit_code) != FALSE &&
                        exit_code == STILL_ACTIVE;
  CloseHandle(process);
  return is_alive;
}

// Whether a game window belongs to a copy that is still running. Ours does
// not exist yet.
bool HasLiveCopy() {
  bool has_copy = false;
  HWND window = nullptr;
  do {
    window = FindWindowExW(nullptr, window, nullptr, kGameTitle);
    DWORD process_id = 0;
    const bool is_found =
        window != nullptr && GetWindowThreadProcessId(window, &process_id) != 0;
    has_copy = has_copy || (is_found && IsAlive(process_id));
  } while (window);
  return has_copy;
}

int __cdecl IsAlreadyRunning() {
  const int answer = core::FromAddress<IsAlreadyRunningFn>(original)();
  const bool is_refused = answer != 0;
  const bool should_start = !is_refused || is_live_copy_allowed;
  if (should_start) {
    return 0;
  }
  const bool has_live_copy = HasLiveCopy();
  if (!has_live_copy) {
    core::Log("single instance: starting past a dead copy's lock");
  }
  return has_live_copy ? answer : 0;
}

}  // namespace

bool RelaxSingleInstance(bool should_allow_live) {
  is_live_copy_allowed = is_live_copy_allowed || should_allow_live;
  static bool is_hooked = false;
  if (!is_hooked) {
    is_hooked = core::RedirectCall("already-running check",
                                   address::kAlreadyRunningCall,
                                   &IsAlreadyRunning, &original);
  }
  return is_hooked;
}

}  // namespace multiverse::sa
