// The grid's rays spread evenly over the picture, edge to edge.
#include "plugins/gta5/depth/rays.h"

#include <cmath>
#include <cstddef>

#include "bridge/depth_block.h"
#include "bridge/protocol.h"
#include "plugins/gta5/camera_math.h"

namespace multiverse::gta5 {
namespace {

bridge::Vector3 Unit(const bridge::Vector3& axis) {
  const float length = std::hypot(axis.x, axis.y, axis.z);
  return {.x = axis.x / length, .y = axis.y / length, .z = axis.z / length};
}

}  // namespace

RayFan FanOf(const bridge::Pose& pose, float aspect) {
  const bridge::Vector3 forward = Unit(pose.camera_forward);
  const bridge::Vector3 up = Unit(pose.camera_up);
  const bridge::Vector3 right = {.x = (forward.y * up.z) - (forward.z * up.y),
                                 .y = (forward.z * up.x) - (forward.x * up.z),
                                 .z = (forward.x * up.y) - (forward.y * up.x)};
  const float half_height =
      std::tan(pose.vertical_fov / 2.0F) * bridge::kDepthMargin;
  return {.origin = ToLosSantos(pose.camera_position),
          .forward = forward,
          .right = right,
          .up = up,
          .half_width = half_height * aspect,
          .half_height = half_height};
}

bridge::Vector3 PointOn(const RayFan& fan, std::size_t cell, float metres) {
  const std::size_t column = cell % bridge::kDepthColumns;
  const std::size_t row = cell / bridge::kDepthColumns;
  const float across = static_cast<float>(column) / (bridge::kDepthColumns - 1);
  const float down = static_cast<float>(row) / (bridge::kDepthRows - 1);
  const float side = ((across * 2.0F) - 1.0F) * fan.half_width;
  const float rise = (1.0F - (down * 2.0F)) * fan.half_height;
  const auto along = [&](float origin, float forward, float right, float up) {
    return origin + (metres * (forward + (right * side) + (up * rise)));
  };
  return {.x = along(fan.origin.x, fan.forward.x, fan.right.x, fan.up.x),
          .y = along(fan.origin.y, fan.forward.y, fan.right.y, fan.up.y),
          .z = along(fan.origin.z, fan.forward.z, fan.right.z, fan.up.z)};
}

float MetresAhead(const RayFan& fan, const bridge::Vector3& point) {
  return ((point.x - fan.origin.x) * fan.forward.x) +
         ((point.y - fan.origin.y) * fan.forward.y) +
         ((point.z - fan.origin.z) * fan.forward.z);
}

}  // namespace multiverse::gta5
