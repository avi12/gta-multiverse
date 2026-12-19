// The frame bridge's peer world (GTA V) as one more doorway of whichever world
// the player is in.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_PEER_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_PEER_H_

#include <optional>

#include "plugins/portals/session.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

// The doorway's place among the current world's, while its peer is there and
// that world's row stands.
std::optional<portal::Anchor> PeerDoor(Session& session);

// Each frame: true when the player's move from `before` to `position` walked
// through the doorway. Sends the peer the player's camera, takes its newest
// picture and, after the pose that says so is out, brings the peer to the
// front: the game pauses once unfocused.
bool PlayPeer(Session& session, const core::View& view,
              const portal::Vector3& before, const portal::Vector3& position,
              float heading);

// Gives the guest the player is in the peer's picture for its doorway.
void ShowPeerInGuest(Session& session, World& current, const core::View& view);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_PEER_H_
