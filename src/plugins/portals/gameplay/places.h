// The worlds, their rows of doorways, and the doorway that links any two.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_PLACES_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_PLACES_H_

#include <cstddef>

#include "engine_api/engine_api.h"
#include "plugins/portals/session.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

// How far past or before a doorway the player of a world is kept.
inline constexpr float kWaitingBefore = 2.0f;
inline constexpr float kBodyHeight = 1.0f;  // A ped's centre above its feet.

// Null for San Andreas.
World* GuestAt(Session& session, std::size_t place);
std::size_t PlaceCount(const Session& session);

// Which of the doorways in `from`'s row leads to `to`.
std::size_t DoorSlot(std::size_t from, std::size_t to);
portal::Anchor DoorAnchor(const Session& session, std::size_t from,
                          std::size_t to);
// The doorway into the frame bridge peer's world, at the end of the current
// world's row. Looks for the ground under it until that has loaded.
portal::Anchor BridgeAnchor(Session& session);
// The doorway in `from` into `to`: `host` is its end in `from`.
portal::Portal Link(const Session& session, std::size_t from, std::size_t to);

// Whether a doorway can lead there: its world runs and its row stands.
bool IsOpen(Session& session, std::size_t place);

// Stands `place`'s row `metres` ahead of `feet`, to be walked into heading
// `heading`.
void PlaceHub(Session& session, std::size_t place, const portal::Vector3& feet,
              float heading, float metres);

// Stands each doorway on its own world's ground, so that walking through keeps
// the player at ground level. Retried until that ground has loaded.
void SettleFloors(Session& session);

// The point `metres` past an anchor (behind it when negative), at body height.
portal::Vector3 Beyond(const portal::Anchor& anchor, float metres);

multiverse::PlayerState Pose(const portal::Vector3& position, float heading);
portal::Vector3 PositionOf(const multiverse::PlayerState& player);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_PLACES_H_
