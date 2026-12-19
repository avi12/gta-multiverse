// The camera San Andreas is rendering with, read on the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_WORLD_CAMERA_H_
#define GTA_MULTIVERSE_SRC_SA_WORLD_CAMERA_H_

#include <optional>

#include "core/geometry.h"

namespace multiverse::sa {

// Empty until the game has created its camera.
std::optional<core::View> ActiveCamera();

// Holds the game's camera at `position`, looking at `target`, until released.
// Nothing nearer than `near_clip` is drawn.
void HoldCamera(const core::Vector3& position, const core::Vector3& target,
                float near_clip);
void ReleaseCamera();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WORLD_CAMERA_H_
