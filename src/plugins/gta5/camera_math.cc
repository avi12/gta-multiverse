// The anchor translation and the forward/up to Euler angles conversion.
#include "plugins/gta5/camera_math.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include "bridge/protocol.h"

namespace multiverse::gta5 {
namespace {

constexpr float kDegreesPerRadian = 180.0F / std::numbers::pi_v<float>;
// Beyond this from the origin, a position is garbage.
constexpr float kWorldLimit = 100000.0F;
constexpr float kShortestAxis = 0.001F;
// Forward this close to vertical leaves yaw to the up vector.
constexpr float kVertical = 0.9999F;
constexpr float kMinFovDegrees = 1.0F;
constexpr float kMaxFovDegrees = 130.0F;
constexpr float kMinNearClip = 0.05F;
constexpr float kMaxNearClip = 100.0F;

float Dot(const bridge::Vector3& left, const bridge::Vector3& right) {
  return (left.x * right.x) + (left.y * right.y) + (left.z * right.z);
}

bool IsInWorld(const bridge::Vector3& point) {
  const bool is_x_in = std::abs(point.x) < kWorldLimit;
  const bool is_y_in = std::abs(point.y) < kWorldLimit;
  const bool is_z_in = std::abs(point.z) < kWorldLimit;
  return is_x_in && is_y_in && is_z_in;
}

std::optional<bridge::Vector3> Unit(const bridge::Vector3& axis) {
  const float length = std::sqrt(Dot(axis, axis));
  const bool is_usable = std::isfinite(length) && length > kShortestAxis;
  if (!is_usable) {
    return std::nullopt;
  }

  return bridge::Vector3{
      .x = axis.x / length, .y = axis.y / length, .z = axis.z / length};
}

Rotation RotationOf(const bridge::Vector3& forward, const bridge::Vector3& up) {
  const float pitch = std::asin(std::clamp(forward.z, -1.0F, 1.0F));
  const bool is_vertical = std::abs(forward.z) > kVertical;
  if (is_vertical) {
    const float sign = std::copysign(1.0F, forward.z);
    return {.pitch = pitch * kDegreesPerRadian,
            .roll = 0.0F,
            .yaw = std::atan2(up.x * sign, -up.y * sign) * kDegreesPerRadian};
  }

  const float yaw = std::atan2(-forward.x, forward.y);
  // Right and up of the same view without roll.
  const bridge::Vector3 level_right = {
      .x = std::cos(yaw), .y = std::sin(yaw), .z = 0.0F};
  const bridge::Vector3 level_up = {.x = std::sin(yaw) * std::sin(pitch),
                                    .y = -std::cos(yaw) * std::sin(pitch),
                                    .z = std::cos(pitch)};
  const float roll = std::atan2(Dot(up, level_right), Dot(up, level_up));
  return {.pitch = pitch * kDegreesPerRadian,
          .roll = roll * kDegreesPerRadian,
          .yaw = yaw * kDegreesPerRadian};
}

}  // namespace

bridge::Vector3 ToLosSantos(const bridge::Vector3& offset) {
  return {.x = kDoorwayAnchor.x + offset.x,
          .y = kDoorwayAnchor.y + offset.y,
          .z = kDoorwayAnchor.z + offset.z};
}

std::optional<CameraShot> ShotOf(const bridge::Pose& pose) {
  const std::optional<bridge::Vector3> forward = Unit(pose.camera_forward);
  const std::optional<bridge::Vector3> up = Unit(pose.camera_up);
  const bool is_placed = IsInWorld(pose.camera_position);
  const bool is_lensed = std::isfinite(pose.vertical_fov) &&
                         pose.vertical_fov > 0.0F &&
                         std::isfinite(pose.near_plane);
  const bool is_usable = forward && up && is_placed && is_lensed;
  if (!is_usable) {
    return std::nullopt;
  }

  return CameraShot{
      .position = ToLosSantos(pose.camera_position),
      .rotation = RotationOf(*forward, *up),
      .vertical_fov = std::clamp(pose.vertical_fov * kDegreesPerRadian,
                                 kMinFovDegrees, kMaxFovDegrees),
      .near_clip = std::clamp(pose.near_plane, kMinNearClip, kMaxNearClip)};
}

}  // namespace multiverse::gta5
