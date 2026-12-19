// multiverse_gta5.asi: the GTA V plugin's loader. It runs the script thread and
// calls multiverse_gta5_gameplay.dll each frame, loading it again whenever it
// is rebuilt. That DLL and the logs live in %LOCALAPPDATA%\gta-multiverse\gta5:
// the game locks every file its own folder held at start-up. This file stays loaded, so it stays small: unloading a script
// while it waits crashes the game. Story mode only.

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <system_error>

#include "core/files/log.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"
#include "main.h"
#include "plugins/gta5/gameplay_api.h"

namespace {

constexpr ULONGLONG kWatchMilliseconds = 1000;
constexpr wchar_t kLog[] = L"multiverse_gta5.log";
constexpr wchar_t kFolder[] = L"gta-multiverse\\gta5";
constexpr wchar_t kGameplay[] = L"multiverse_gta5_gameplay.dll";

struct Gameplay {
  HMODULE module = nullptr;
  decltype(&MultiverseGta5Start) start = nullptr;
  decltype(&MultiverseGta5Frame) frame = nullptr;
  decltype(&MultiverseGta5Stop) stop = nullptr;
  void* session = nullptr;
};

std::atomic<bool> g_is_enabled = true;

void OnKey(DWORD key, WORD /*repeats*/, BYTE /*scan_code*/, BOOL /*extended*/,
           BOOL /*alt*/, BOOL was_down, BOOL is_up) {
  const bool is_press = key == VK_F8 && was_down == FALSE && is_up == FALSE;
  if (is_press) {
    g_is_enabled = !g_is_enabled;
    multiverse::core::Log("gta5: F8, driving %s", g_is_enabled ? "on" : "off");
  }
}

// Replaces the running logic; keeps the old one if the new one is bad.
void Swap(Gameplay& running, const std::filesystem::path& library,
          const std::filesystem::path& log) {
  const auto copy = multiverse::core::ShadowCopy(library);
  Gameplay next = {copy.empty() ? nullptr : LoadLibraryW(copy.c_str())};
  const bool is_usable = next.module &&
                         multiverse::core::FindExport(
                             next.module, "MultiverseGta5Start", next.start) &&
                         multiverse::core::FindExport(
                             next.module, "MultiverseGta5Frame", next.frame) &&
                         multiverse::core::FindExport(
                             next.module, "MultiverseGta5Stop", next.stop);
  if (!is_usable) {
    multiverse::core::Log("gta5: cannot load %ls", library.c_str());
    return;
  }
  if (running.module) {
    running.stop(running.session);
    FreeLibrary(running.module);
  }
  next.session = next.start(log.c_str());
  running = next;
  multiverse::core::Log("gta5: gameplay loaded");
}

std::filesystem::path Folder() {
  std::array<wchar_t, MAX_PATH> local = {};
  GetEnvironmentVariableW(L"LOCALAPPDATA", local.data(),
                          static_cast<DWORD>(local.size()));
  return std::filesystem::path(local.data()) / kFolder;
}

void Run() {
  const std::filesystem::path folder = Folder();
  std::error_code ignored;
  std::filesystem::create_directories(folder, ignored);
  multiverse::core::InitLog(folder / kLog);
  multiverse::core::Log("gta5: running, game version %d",
                        static_cast<int>(getGameVersion()));
  Gameplay gameplay;
  std::uint64_t written = 0;
  ULONGLONG watched_ms = 0;
  while (true) {
    const ULONGLONG now_ms = GetTickCount64();
    const bool is_watch_due = now_ms - watched_ms >= kWatchMilliseconds;
    if (is_watch_due) {
      watched_ms = now_ms;
      const auto latest = multiverse::core::WriteTime(folder / kGameplay);
      const bool is_new = latest != 0 && latest != written;
      if (is_new) {
        written = latest;
        Swap(gameplay, folder / kGameplay, folder / kLog);
      }
    }
    if (gameplay.session) {
      gameplay.frame(gameplay.session, g_is_enabled);
    }

    WAIT(0);
  }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  const bool is_detaching = reason == DLL_PROCESS_DETACH;
  if (is_attaching) {
    scriptRegister(module, &Run);
    keyboardHandlerRegister(&OnKey);
  } else if (is_detaching) {
    keyboardHandlerUnregister(&OnKey);
    scriptUnregister(module);
  }
  return TRUE;
}
