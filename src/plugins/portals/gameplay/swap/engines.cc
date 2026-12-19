// Engine changes reach the running game by restarting the guest from the new
// DLL.

#include "plugins/portals/gameplay/swap/engines.h"

#include <cstdint>

#include "core/files/log.h"
#include "core/files/shadow_copy.h"

namespace multiverse::portals {
namespace {

constexpr std::uint64_t kCheckMilliseconds = 1000;
constexpr std::uint64_t kBytesPerMegabyte = 1024ULL * 1024;

// Every restart leaves the old engine loaded, and a 32-bit game has little
// room: a guest that runs out of it faults while loading textures.
void LogRoomLeft() {
  MEMORYSTATUSEX memory = {.dwLength = sizeof(MEMORYSTATUSEX)};
  if (GlobalMemoryStatusEx(&memory)) {
    core::Log("memory: %llu of %llu MB of address space free",
              memory.ullAvailVirtual / kBytesPerMegabyte,
              memory.ullTotalVirtual / kBytesPerMegabyte);
  }
}

bool IsRebuilt(const World& world) {
  const std::uint64_t written = core::WriteTime(world.paths.engine);
  return written != 0 && written != world.engine_time;
}

}  // namespace

void StartGuest(World& world, HWND window, IDirect3DDevice9* device) {
  world.engine_time = core::WriteTime(world.paths.engine);
  world.guest.Start(world.paths, window, device);
  LogRoomLeft();
}

bool HasRebuiltEngine(Session& session) {
  const std::uint64_t now = GetTickCount64();
  const bool is_too_soon = now - session.last_engine_check < kCheckMilliseconds;
  if (is_too_soon) {
    return false;
  }
  session.last_engine_check = now;
  for (const auto& world : session.worlds) {
    const bool is_wanted = !world->guest.IsBroken() && IsRebuilt(*world);
    if (is_wanted) {
      return true;
    }
  }
  return false;
}

void RestartRebuiltEngines(Session& session, HWND window,
                           IDirect3DDevice9* device) {
  for (const auto& world : session.worlds) {
    const bool is_rebuilt = IsRebuilt(*world);
    const bool is_stuck = is_rebuilt && world->guest.IsBroken();
    if (is_stuck) {
      core::Log(
          "swap: %ls faulted earlier; restart the game to load the new one",
          world->paths.engine.filename().c_str());
      world->engine_time = core::WriteTime(world->paths.engine);
      continue;
    }
    if (is_rebuilt) {
      core::Log("swap: restarting %ls", world->paths.engine.filename().c_str());
      world->guest.Stop();
      StartGuest(*world, window, device);
    }
  }
}

}  // namespace multiverse::portals
