// The state of the running portals, owned by the gameplay DLL. A swap starts it
// afresh, so it may change freely.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "plugins/portals/gameplay/bridge/doorway.h"
#include "portal/guest_world.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

// Worlds are numbered: San Andreas first, then the guests in `worlds` order.
constexpr std::size_t kHostPlace = 0;
// San Andreas and the guests; each has a doorway to the others and the bridge's.
constexpr std::size_t kMaxPlaces = 3;
static_assert(kMaxPlaces <= multiverse::kMaxDoors);

struct World {
  portal::GuestPaths paths;
  portal::GuestWorld guest;
  std::uint64_t engine_time = 0;  // Write time of the engine DLL started.
};

// Where a world's row of doorways stands, facing the way you walk into them.
struct Hub {
  portal::Anchor centre = {};
  // The ground under the doorway to each place, once its world has told it.
  std::array<std::optional<float>, kMaxPlaces> floors = {};
  std::optional<float> bridge_floor;  // Under the bridge's doorway.
  bool is_placed = false;
  bool is_shown = false;  // Its world was drawn for a doorway this frame.
  core::View view = {};   // The camera that drawing was for.
};

// Where the player goes back to once a restarted guest has them again.
struct Resume {
  std::size_t place = kHostPlace;
  multiverse::PlayerState player = {};
};

struct Session {
  std::optional<Resume> resume;
  std::vector<std::unique_ptr<World>> worlds;
  std::array<Hub, kMaxPlaces> hubs = {};
  BridgeDoorway bridge;
  std::size_t inside = kHostPlace;     // The world the player is in.
  portal::Vector3 last_position = {};  // Theirs, in that world.
  LARGE_INTEGER last_tick = {};
  int settled_frames = 0;
  std::uint64_t last_engine_check = 0;  // GetTickCount64.
  bool has_booted = false;  // Tried once; a failed or faulted guest stays off.
  bool is_hotkey_held = false;
};

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_SESSION_H_
