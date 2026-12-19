// The camera San Andreas is rendering with, read on the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_CAMERA_H_
#define GTA_MULTIVERSE_SRC_SA_CAMERA_H_

#include <optional>

#include "sa/player.h"

namespace multiverse::sa {

struct CameraState {
  Vector3 position;
  Vector3 forward;
  Vector3 up;
  float tan_half_vertical_fov;
};

// Empty until the game has created its camera.
std::optional<CameraState> ActiveCamera();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_CAMERA_H_
