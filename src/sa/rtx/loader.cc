// multiverse_rtx.asi: loads multiverse_rtx_live.dll and swaps it for a rebuilt
// one while the game runs. Only a change to this file or live_api.h needs a
// restart.

#include <windows.h>

#include <cstdint>
#include <filesystem>

#include "core/files/log.h"
#include "core/files/paths.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"
#include "sa/hooks/frame_events.h"
#include "sa/rtx/live_api.h"

namespace multiverse::rtx {
namespace {

constexpr ULONGLONG kWatchIntervalMs = 1000;

HMODULE module = nullptr;
decltype(&::MultiverseRtxFrame) frame = nullptr;
decltype(&::MultiverseRtxStop) stop = nullptr;
std::uint64_t loaded_time = 0;
ULONGLONG last_watch = 0;

void Swap(const std::filesystem::path& library) {
  const auto copy = core::ShadowCopy(library);
  const HMODULE next = copy.empty() ? nullptr : LoadLibraryW(copy.c_str());
  const auto next_frame = next ? core::FunctionFrom<decltype(frame)>(
                                     GetProcAddress(next, "MultiverseRtxFrame"))
                               : nullptr;
  const auto next_stop = next ? core::FunctionFrom<decltype(stop)>(
                                    GetProcAddress(next, "MultiverseRtxStop"))
                              : nullptr;
  const bool is_usable = next_frame != nullptr && next_stop != nullptr;
  if (!is_usable) {
    core::Log("swap: cannot use %ls; keeping the old one", library.c_str());
    if (next) {
      FreeLibrary(next);
    }
    return;
  }
  if (module) {
    stop();
    FreeLibrary(module);
  }
  module = next;
  frame = next_frame;
  stop = next_stop;
  core::Log("swap: rtx live loaded");
}

void OnFrame() {
  static const auto kPlugins = core::PluginDirectory();
  const ULONGLONG now = GetTickCount64();
  const bool is_watch_due = now - last_watch >= kWatchIntervalMs;
  if (is_watch_due) {
    last_watch = now;
    const auto library = kPlugins / L"multiverse\\multiverse_rtx_live.dll";
    const std::uint64_t time = core::WriteTime(library);
    const bool is_new = time != 0 && time != loaded_time;
    if (is_new) {
      loaded_time = time;
      Swap(library);
    }
  }
  if (frame) {
    frame(kPlugins.c_str());
  }
}

}  // namespace
}  // namespace multiverse::rtx

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  if (is_attaching) {
    DisableThreadLibraryCalls(instance);
    multiverse::core::InitLog(multiverse::core::PluginDirectory() /
                              L"multiverse_rtx.log");
    multiverse::sa::RunEveryFrame(&multiverse::rtx::OnFrame);
  }
  return TRUE;
}
