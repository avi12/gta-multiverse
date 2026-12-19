// Gives each upright thin thing in a grid of distances, such as a pole, one
// distance for its whole height, so that redrawing it cannot bend it.
#ifndef GTA_MULTIVERSE_SRC_PORTAL_STRAIGHTEN_H_
#define GTA_MULTIVERSE_SRC_PORTAL_STRAIGHTEN_H_

#include <span>

namespace multiverse::portal {

// `metres` holds rows of `columns` cells from the top, 0 for the sky. Only
// narrow things standing nearer than what is beside them change, with a margin
// to either side; level ground and wide things stay as they were.
void StraightenThin(std::span<float> metres, int columns);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_STRAIGHTEN_H_
