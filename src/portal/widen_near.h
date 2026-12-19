// Widens whatever is near in a grid of nearness (one over metres, 0 for the
// sky), so that a thing as thin as a pole moves in one piece with its edges.
#ifndef GTA_MULTIVERSE_SRC_PORTAL_WIDEN_NEAR_H_
#define GTA_MULTIVERSE_SRC_PORTAL_WIDEN_NEAR_H_

#include <span>

namespace multiverse::portal {

// Gives each of the `columns` cells of every row the nearest value within
// `radius` cells to either side. Level ground, the same all along a row, is
// unchanged.
void WidenNear(std::span<float> nearness, int columns, int radius);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_WIDEN_NEAR_H_
