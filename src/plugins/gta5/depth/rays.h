// Where each ray of the depth grid goes. Pure arithmetic: tested by
// tools\gta5\test.cmd.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_RAYS_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_RAYS_H_

#include <cstddef>

#include "bridge/protocol.h"

namespace multiverse::gta5 {

// One camera's rays, in Los Santos.
struct RayFan {
  bridge::Vector3 origin;
  bridge::Vector3 forward;  // Unit, as are the next two.
  bridge::Vector3 right;
  bridge::Vector3 up;
  float half_width;  // Tangents of the half angles.
  float half_height;
};

// The fan of a pose's camera, for a picture `aspect` times as wide as high.
RayFan FanOf(const bridge::Pose& pose, float aspect);

// The point of ray `cell` that is `metres` along the forward axis.
bridge::Vector3 PointOn(const RayFan& fan, std::size_t cell, float metres);

// How far `point` is along the forward axis.
float MetresAhead(const RayFan& fan, const bridge::Vector3& point);

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_RAYS_H_
