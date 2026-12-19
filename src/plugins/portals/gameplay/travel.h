// Taking the player through a doorway from one world into another.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_TRAVEL_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_TRAVEL_H_

#include <cstddef>

#include "engine_api/engine_api.h"
#include "plugins/portals/session.h"

namespace multiverse::portals {

// Moves the player from the world they are in to `to`. `player` is them as
// they walk into the doorway, in the coordinates of the world they leave.
void Travel(Session& session, std::size_t to,
            const multiverse::PlayerState& player);

// Stands the player just outside the current world's bridge doorway, facing
// away from it.
void ReturnFromBridge(Session& session);

// Brings the player of a guest that has stopped back to San Andreas.
void Abandon(Session& session);

// Puts the player back into the guest an engine swap took them out of, as soon
// as it is ready. True on the frame that happens.
bool HasReturned(Session& session);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_TRAVEL_H_
