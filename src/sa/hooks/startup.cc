// Hooks WinMain and device selection for the start-up callbacks and clean exit.

#include "sa/hooks/startup.h"

#include <windows.h>

#include <cstdint>
#include <vector>

#include "core/files/log.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

using WinMainFn = int(WINAPI*)(HINSTANCE, HINSTANCE, LPSTR, int);
using GetNumSubSystemsFn = int(__cdecl*)();

core::Address original_win_main = 0;
core::Address original_select_device_call = 0;

std::vector<StartupCallback>& PluginsLoadedCallbacks() {
  static std::vector<StartupCallback> callbacks;
  return callbacks;
}

std::vector<StartupCallback>& WindowCallbacks() {
  static std::vector<StartupCallback> callbacks;
  return callbacks;
}

void RunAll(const char* when, std::vector<StartupCallback>& callbacks) {
  if (callbacks.empty()) {
    return;
  }
  core::Log("%s: running %zu start-up callbacks", when, callbacks.size());
  for (StartupCallback callback : callbacks) {
    callback();
  }
  callbacks.clear();
}

bool should_end_at_quit = false;

// `mov eax, [0xC17054]` starts with these two bytes; they become a jump.
constexpr std::uint8_t kMovEaxFromMemory = 0xA1;
constexpr std::uint8_t kWindowHandleLowByte = 0x54;
constexpr std::uint8_t kToNotRunning = 0x12;

int WINAPI WinMainAfterPlugins(HINSTANCE instance, HINSTANCE previous,
                               LPSTR command_line, int show) {
  RunAll("plugins loaded (at WinMain)", PluginsLoadedCallbacks());
  const int result = core::FromAddress<WinMainFn>(original_win_main)(
      instance, previous, command_line, show);
  if (should_end_at_quit) {
    // The game has saved and shut down by now; only unloading is left.
    TerminateProcess(GetCurrentProcess(), static_cast<UINT>(result));
  }
  return result;
}

int __cdecl SelectDeviceStart() {
  RunAll("plugins loaded (at device selection)", PluginsLoadedCallbacks());
  RunAll("window exists", WindowCallbacks());
  return core::FromAddress<GetNumSubSystemsFn>(original_select_device_call)();
}

bool HookSelectDeviceStart() {
  return original_select_device_call != 0 ||
         core::RedirectCall("device selection start",
                            address::kSelectDeviceStartCall, &SelectDeviceStart,
                            &original_select_device_call);
}

}  // namespace

bool InstallCleanExit() {
  should_end_at_quit = true;
  return core::PatchBytes("ignore a windowless copy",
                          address::kRunningWithoutWindow,
                          {kMovEaxFromMemory, kWindowHandleLowByte},
                          {core::kJmpShort, kToNotRunning});
}

bool RunAfterPluginsLoaded(StartupCallback callback) {
  // The WinMain hook only fires with early-loading loaders; the device
  // selection hook catches the rest.
  const bool is_win_main_unhooked = original_win_main == 0;
  if (is_win_main_unhooked) {
    core::RedirectCall("WinMain", address::kWinMainCall, &WinMainAfterPlugins,
                       &original_win_main);
  }
  if (!HookSelectDeviceStart()) {
    return false;
  }
  PluginsLoadedCallbacks().push_back(callback);
  return true;
}

bool RunOnceWindowExists(StartupCallback callback) {
  if (!HookSelectDeviceStart()) {
    return false;
  }
  WindowCallbacks().push_back(callback);
  return true;
}

}  // namespace multiverse::sa
