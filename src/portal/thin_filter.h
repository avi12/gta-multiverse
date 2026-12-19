// Takes things thinner than the rays can follow out of a grid of nearness
// (one over metres, 0 for the sky), leaving them the distance of what is behind.
#ifndef GTA_MULTIVERSE_SRC_PORTAL_THIN_FILTER_H_
#define GTA_MULTIVERSE_SRC_PORTAL_THIN_FILTER_H_

#include <span>

namespace multiverse::portal {

// Removes, along each row of `columns` cells, whatever is nearer than its
// surroundings and at most twice `radius` cells wide. Wider things, edges and
// evenly sloping surfaces stay as they were.
void RemoveThin(std::span<float> nearness, int columns, int radius);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_THIN_FILTER_H_
