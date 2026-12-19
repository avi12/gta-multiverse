#include "plugins/portals/host.h"

#include <windows.h>

#include <vector>

#include "core/files/log.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"
#include "plugins/portals/gameplay_api.h"
#include "sa/hooks/frame_events.h"
#include "sa/hooks/scene_events.h"

namespace multiverse::portals {
namespace {

constexpr ULONGLONG kWatchIntervalMs = 1000;

struct Gameplay {
  HMODULE module = nullptr;
  decltype(&::MultiverseGameplayStart) start = nullptr;
  decltype(&::MultiverseGameplayStop) stop = nullptr;
  decltype(&::MultiverseGameplayFrame) frame = nullptr;
  decltype(&::MultiverseGameplayAfterWorld) after_world = nullptr;
  decltype(&::MultiverseGameplayAfterHud) after_hud = nullptr;
};

struct Host {
  std::vector<portal::GuestPaths> guests;
  void* state = nullptr;  // The loaded gameplay DLL's own.
  KeptRows kept = {};
  Gameplay gameplay;
  std::filesystem::path gameplay_path;
  std::filesystem::path log_path;
  std::uint64_t gameplay_time = 0;
  ULONGLONG last_watch = 0;
};

Host& GetHost() {
  static Host host;
  return host;
}

template <typename Function>
bool Find(HMODULE module, const char* name, Function& function) {
  function = core::FunctionFrom<Function>(GetProcAddress(module, name));
  return function != nullptr;
}

void* StartGameplay(Host& host, const Gameplay& gameplay) {
  std::vector<GuestConfig> guests;
  guests.reserve(host.guests.size());
  for (const portal::GuestPaths& paths : host.guests) {
    guests.push_back({paths.engine.c_str(), paths.game_directory.c_str(),
                      paths.log.c_str()});
  }
  return gameplay.start(guests.data(), guests.size(), &host.kept,
                        host.log_path.c_str());
}

// Replaces the running gameplay DLL; keeps the old one if the new one is bad.
void SwapGameplay(Host& host) {
  // Each step is logged, so a freeze mid-swap shows where it stopped.
  core::Log("swap: loading gameplay");
  const auto copy = core::ShadowCopy(host.gameplay_path);
  HMODULE module = copy.empty() ? nullptr : LoadLibraryW(copy.c_str());
  if (!module) {
    core::Log("swap: cannot load %ls", host.gameplay_path.c_str());
    return;
  }
  Gameplay next = {module};
  const bool is_usable =
      Find(module, "MultiverseGameplayStart", next.start) &&
      Find(module, "MultiverseGameplayStop", next.stop) &&
      Find(module, "MultiverseGameplayFrame", next.frame) &&
      Find(module, "MultiverseGameplayAfterWorld", next.after_world) &&
      Find(module, "MultiverseGameplayAfterHud", next.after_hud);
  if (!is_usable) {
    core::Log("swap: not a gameplay DLL; keeping the old one");
    FreeLibrary(module);
    return;
  }
  core::Log("swap: stopping the old gameplay");
  if (host.gameplay.module) {
    host.gameplay.stop(host.state, &host.kept);
    FreeLibrary(host.gameplay.module);
  }
  core::Log("swap: starting the new gameplay");
  host.gameplay = next;
  host.state = StartGameplay(host, next);
  core::Log("swap: gameplay loaded");
}

// Loads the gameplay DLL again if it was rebuilt since the last look. It does
// the same for the guest engines itself.
void Watch(Host& host) {
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now - host.last_watch < kWatchIntervalMs;
  if (is_too_soon) {
    return;
  }
  host.last_watch = now;
  const std::uint64_t gameplay_time = core::WriteTime(host.gameplay_path);
  const bool is_gameplay_new =
      gameplay_time != 0 && gameplay_time != host.gameplay_time;
  if (is_gameplay_new) {
    host.gameplay_time = gameplay_time;
    SwapGameplay(host);
  }
}

void OnFrame() {
  Host& host = GetHost();
  Watch(host);
  if (host.gameplay.module) {
    host.gameplay.frame(host.state);
  }
}

void AfterWorld() {
  Host& host = GetHost();
  if (host.gameplay.module) {
    host.gameplay.after_world(host.state);
  }
}

void AfterHud() {
  Host& host = GetHost();
  if (host.gameplay.module) {
    host.gameplay.after_hud(host.state);
  }
}

}  // namespace

bool StartHost(const std::vector<portal::GuestPaths>& guests,
               const std::filesystem::path& gameplay,
               const std::filesystem::path& log) {
  Host& host = GetHost();
  host.gameplay_path = gameplay;
  host.log_path = log;
  host.guests = guests;
  const bool has_frame_hook = sa::RunEveryFrame(&OnFrame);
  const bool has_scene_hook = sa::RunAfterWorldRender(&AfterWorld);
  const bool has_hud_hook = sa::RunAfterHud(&AfterHud);
  return has_frame_hook && has_scene_hook && has_hud_hook;
}

}  // namespace multiverse::portals
