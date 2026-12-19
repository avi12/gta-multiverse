// The camera San Andreas is rendering with, read on the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_CAMERA_H_
#define GTA_MULTIVERSE_SRC_SA_CAMERA_H_

#include <optional>

#include "core/geometry.h"

namespace multiverse::sa {

// Empty until the game has created its camera.
std::optional<core::View> ActiveCamera();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_CAMERA_H_
