#include "plugins/portals/host.h"

#include <windows.h>

#include <memory>

#include "core/log.h"
#include "core/memory.h"
#include "core/shadow_copy.h"
#include "plugins/portals/gameplay_api.h"
#include "sa/frame_events.h"
#include "sa/host_input.h"
#include "sa/scene_events.h"

namespace multiverse::portals {
namespace {

constexpr ULONGLONG kWatchIntervalMs = 1000;

using FileTime = ULONGLONG;

struct Gameplay {
  HMODULE module = nullptr;
  decltype(&::MultiverseGameplayFrame) frame = nullptr;
  decltype(&::MultiverseGameplayAfterWorld) after_world = nullptr;
  decltype(&::MultiverseGameplayAfterHud) after_hud = nullptr;
};

struct Host {
  Session session;
  Gameplay gameplay;
  std::filesystem::path gameplay_path;
  std::filesystem::path log_path;
  FileTime gameplay_time = 0;
  std::vector<FileTime> engine_times;
  ULONGLONG last_watch = 0;
};

Host& GetHost() {
  static Host host;
  return host;
}

// The time `file` was written, or zero if it cannot be read.
FileTime WriteTime(const std::filesystem::path& file) {
  WIN32_FILE_ATTRIBUTE_DATA data = {};
  const bool is_unreadable =
      GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data) == FALSE;
  if (is_unreadable) {
    return 0;
  }
  return ULARGE_INTEGER{
      {data.ftLastWriteTime.dwLowDateTime, data.ftLastWriteTime.dwHighDateTime}}
      .QuadPart;
}

// Replaces the running gameplay DLL; keeps the old one if the new one is bad.
void SwapGameplay(Host& host) {
  const auto copy = core::ShadowCopy(host.gameplay_path);
  HMODULE module = copy.empty() ? nullptr : LoadLibraryW(copy.c_str());
  if (!module) {
    core::Log("swap: cannot load %ls", host.gameplay_path.c_str());
    return;
  }
  const auto attach = core::FunctionFrom<decltype(&::MultiverseGameplayAttach)>(
      GetProcAddress(module, "MultiverseGameplayAttach"));
  Gameplay next = {module};
  next.frame = core::FunctionFrom<decltype(next.frame)>(
      GetProcAddress(module, "MultiverseGameplayFrame"));
  next.after_world = core::FunctionFrom<decltype(next.after_world)>(
      GetProcAddress(module, "MultiverseGameplayAfterWorld"));
  next.after_hud = core::FunctionFrom<decltype(next.after_hud)>(
      GetProcAddress(module, "MultiverseGameplayAfterHud"));
  const bool is_usable =
      attach != nullptr && next.frame != nullptr &&
      next.after_world != nullptr && next.after_hud != nullptr &&
      attach(kSessionVersion, sizeof(Session), host.log_path.c_str());
  if (!is_usable) {
    core::Log("swap: gameplay needs a game restart");
    FreeLibrary(module);
    return;
  }
  if (host.gameplay.module) {
    FreeLibrary(host.gameplay.module);
  }
  host.gameplay = next;
  core::Log("swap: gameplay loaded");
}

// Restarts a guest whose DLL was rebuilt. Its world starts over.
void SwapEngine(Host& host, World& world) {
  const bool is_player_in_it = host.session.inside == &world;
  if (is_player_in_it) {
    host.session.inside = nullptr;
    sa::FreezePlayer(false);
  }
  core::Log("swap: restarting %ls", world.paths.engine.filename().c_str());
  D3DDEVICE_CREATION_PARAMETERS creation = {.DeviceType = D3DDEVTYPE_HAL};
  IDirect3DDevice9* device = world.guest.Device();
  device->GetCreationParameters(&creation);
  world.guest.Stop();
  world.door.reset();
  world.guest.Start(world.paths, creation.hFocusWindow, device);
}

// Loads whatever has been rebuilt since the last look.
void Watch(Host& host) {
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now - host.last_watch < kWatchIntervalMs;
  if (is_too_soon) {
    return;
  }
  host.last_watch = now;
  const FileTime gameplay_time = WriteTime(host.gameplay_path);
  const bool is_gameplay_new =
      gameplay_time != FileTime{0} && gameplay_time != host.gameplay_time;
  if (is_gameplay_new) {
    host.gameplay_time = gameplay_time;
    SwapGameplay(host);
  }
  for (std::size_t i_world = 0; i_world < host.session.worlds.size();
       ++i_world) {
    World& world = *host.session.worlds[i_world];
    const FileTime time = WriteTime(world.paths.engine);
    const bool is_engine_new = world.guest.IsRunning() && time != FileTime{0} &&
                               time != host.engine_times[i_world];
    if (is_engine_new) {
      host.engine_times[i_world] = time;
      SwapEngine(host, world);
    }
  }
}

void OnFrame() {
  Host& host = GetHost();
  Watch(host);
  if (host.gameplay.module) {
    host.gameplay.frame(&host.session);
  }
}

void AfterWorld() {
  Host& host = GetHost();
  if (host.gameplay.module) {
    host.gameplay.after_world(&host.session);
  }
}

void AfterHud() {
  Host& host = GetHost();
  if (host.gameplay.module) {
    host.gameplay.after_hud(&host.session);
  }
}

}  // namespace

bool StartHost(const std::vector<portal::GuestPaths>& guests,
               const std::filesystem::path& gameplay,
               const std::filesystem::path& log) {
  Host& host = GetHost();
  host.gameplay_path = gameplay;
  host.log_path = log;
  for (const portal::GuestPaths& paths : guests) {
    auto world = std::make_unique<World>();
    world->paths = paths;
    host.session.worlds.push_back(std::move(world));
    host.engine_times.push_back(WriteTime(paths.engine));
  }
  const bool has_frame_hook = sa::RunEveryFrame(&OnFrame);
  const bool has_scene_hook = sa::RunAfterWorldRender(&AfterWorld);
  const bool has_hud_hook = sa::RunAfterHud(&AfterHud);
  return has_frame_hook && has_scene_hook && has_hud_hook;
}

}  // namespace multiverse::portals
