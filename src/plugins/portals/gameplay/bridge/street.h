// The peer's street, as scanned, placed around the San Andreas doorway.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_STREET_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_STREET_H_

#include <vector>

#include "bridge/scenery/scenery.h"
#include "core/geometry.h"

namespace multiverse::portals {

// Fills `placed` with the scan as points in San Andreas, around the doorway
// floor. Each point beside a much nearer one is pulled in to its distance, so a
// thin thing such as a pole is drawn whole instead of torn between itself and
// what stands behind it.
void PlaceStreet(const bridge::SceneryPoint* scan, const core::Vector3& floor,
                 std::vector<core::Vector3>& placed);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_STREET_H_
