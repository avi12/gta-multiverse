// The row of doorways on Grove Street, one per guest game, and the player's
// trips through them.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GATEWAY_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GATEWAY_H_

#include <vector>

#include "portal/guest_world.h"

namespace multiverse::portals {

// Opens one doorway per entry of `guests`, in order from left to right. Must
// be called once, from DllMain. Returns false if a game hook failed.
bool OpenGateway(const std::vector<portal::GuestPaths>& guests);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GATEWAY_H_
