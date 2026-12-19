// From a bridge pose, in San Andreas axes, to what a GTA V scripted
// camera takes. Pure arithmetic: no game calls, tested by tools\gta5\test.cmd.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_CAMERA_MATH_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_CAMERA_MATH_H_

#include <optional>

#include "bridge/protocol.h"

namespace multiverse::gta5 {

// The mapping anchor: the floor of the San Andreas doorway, the origin of the
// positions the host sends, is this Los Santos spot (Forum Drive, in front of
// Franklin's aunt's house). Both worlds are metres, x east, y north, z up, so
// the mapping only moves.
inline constexpr bridge::Vector3 kDoorwayAnchor = {
    .x = -18.0F, .y = -1456.0F, .z = 29.47F};  // z: the pavement.

// SET_CAM_ROT's angles in degrees, for rotation order 2.
struct Rotation {
  float pitch;  // Around x: positive looks up.
  float roll;   // Around y: positive drops the right side.
  float yaw;    // Around z: 0 faces north, positive turns left.
};

struct CameraShot {
  bridge::Vector3 position;  // Los Santos.
  Rotation rotation;
  float vertical_fov;  // Degrees.
  float near_clip;     // Metres.
};

// `offset` is from the doorway floor.
bridge::Vector3 ToLosSantos(const bridge::Vector3& offset);

// Nothing if the peer's numbers cannot make a camera.
std::optional<CameraShot> ShotOf(const bridge::Pose& pose);

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_CAMERA_MATH_H_
