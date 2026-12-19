// What the portals keep across a hot swap of the gameplay DLL. The host plugin
// owns it; the gameplay DLL works on it. Bump kSessionVersion on any change to
// these structs or GuestWorld's members: a mismatched swap is then refused.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_

#include <windows.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "portal/guest_world.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

constexpr std::uint32_t kSessionVersion = 4;

struct World {
  portal::GuestPaths paths;
  portal::GuestWorld guest;
  std::uint64_t engine_time = 0;  // Write time of the engine DLL started.
  std::optional<portal::Portal> door;
  portal::Vector3 guest_player = {};  // While the player is inside.
  bool is_visible = false;
};

// Only the host adds to or frees the containers: each DLL has its own heap.
struct Session {
  std::vector<std::unique_ptr<World>> worlds;
  World* inside = nullptr;
  portal::Portal inside_door;  // Valid while `inside` is set.
  portal::Vector3 host_player = {};
  LARGE_INTEGER last_tick = {};
  int settled_frames = 0;
  std::uint64_t last_engine_check = 0;  // GetTickCount64.
  bool has_booted = false;  // Tried once; a failed or faulted guest stays off.
};

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
