// Where a player arriving from San Andreas stands in Los Santos, and the
// doorway back. Pure arithmetic, tested by tools\gta5\test.cmd.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_DOORSTEP_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_DOORSTEP_H_

#include "portal/portal_math.h"

namespace multiverse::gta5 {

// The doorway walked out of by a player arriving with `heading` (radians) at
// the mapping anchor, to be walked into the other way.
portal::Anchor ReturnDoorway(float heading);

// Where that player's centre is put: just past the doorway, facing away.
portal::Vector3 ArrivalPoint(const portal::Anchor& doorway);

// A doorway a few metres ahead of a player centred at `centre` and facing
// `forward`, to be walked into.
portal::Anchor DoorwayAhead(const portal::Vector3& centre,
                            const portal::Vector3& forward);

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_DOORSTEP_H_
