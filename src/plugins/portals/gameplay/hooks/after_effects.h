// Draws the doorways after San Andreas' effects, or the sun's glare would be
// drawn over them. Installed by the swappable half itself, so it can move
// while the game runs.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HOOKS_AFTER_EFFECTS_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HOOKS_AFTER_EFFECTS_H_

#include "plugins/portals/session.h"

namespace multiverse::portals {

// Starts drawing `session`'s doorways, until StopDrawingAfterEffects.
void DrawAfterEffects(Session& session);

// Puts the game's call back, before this module is swapped out.
void StopDrawingAfterEffects();

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HOOKS_AFTER_EFFECTS_H_
