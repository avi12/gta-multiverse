// What the portals keep across a hot swap of the gameplay DLL. The host plugin
// owns it; the gameplay DLL works on it. Bump kSessionVersion on any change to
// these structs or GuestWorld's members: a mismatched swap is then refused.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "portal/guest_world.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

constexpr std::uint32_t kSessionVersion = 5;

// Worlds are numbered: San Andreas first, then the guests in `worlds` order.
constexpr std::size_t kHostPlace = 0;
constexpr std::size_t kMaxPlaces = multiverse::kMaxDoors + 1;

struct World {
  portal::GuestPaths paths;
  portal::GuestWorld guest;
  std::uint64_t engine_time = 0;  // Write time of the engine DLL started.
};

// Where a world's row of doorways stands, facing the way you walk into them.
struct Hub {
  portal::Anchor centre = {};
  bool is_placed = false;
  bool is_shown = false;  // Its world was drawn for a doorway this frame.
};

// Only the host adds to or frees the containers: each DLL has its own heap.
struct Session {
  std::vector<std::unique_ptr<World>> worlds;
  std::array<Hub, kMaxPlaces> hubs = {};
  std::size_t inside = kHostPlace;     // The world the player is in.
  portal::Vector3 last_position = {};  // Theirs, in that world.
  float view_tan = 0.0f;  // Half the field of view, taken from San Andreas.
  LARGE_INTEGER last_tick = {};
  int settled_frames = 0;
  std::uint64_t last_engine_check = 0;  // GetTickCount64.
  bool has_booted = false;  // Tried once; a failed or faulted guest stays off.
  bool is_hotkey_held = false;
};

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
