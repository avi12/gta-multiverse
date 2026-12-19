// Checks the GTA V camera arithmetic: angles built the way the game composes
// them (order 2: yaw, pitch, roll) must come back. Exits non-zero on failure.
#include "plugins/gta5/camera_math.h"

#include <cmath>
#include <cstdio>
#include <numbers>
#include <optional>

#include "bridge/protocol.h"

namespace {

constexpr float kRadiansPerDegree = std::numbers::pi_v<float> / 180.0F;
constexpr float kTolerance = 0.05F;
constexpr float kFovRadians = 1.0F;
constexpr float kNearPlane = 0.3F;

bridge::Pose PoseOf(const multiverse::gta5::Rotation& angles) {
  const float pitch = angles.pitch * kRadiansPerDegree;
  const float roll = angles.roll * kRadiansPerDegree;
  const float yaw = angles.yaw * kRadiansPerDegree;
  const bridge::Vector3 right = {
      .x = std::cos(yaw), .y = std::sin(yaw), .z = 0.0F};
  const bridge::Vector3 up = {.x = std::sin(yaw) * std::sin(pitch),
                              .y = -std::cos(yaw) * std::sin(pitch),
                              .z = std::cos(pitch)};
  bridge::Pose pose{};
  pose.camera_forward = {.x = -std::sin(yaw) * std::cos(pitch),
                         .y = std::cos(yaw) * std::cos(pitch),
                         .z = std::sin(pitch)};
  pose.camera_up = {.x = (up.x * std::cos(roll)) + (right.x * std::sin(roll)),
                    .y = (up.y * std::cos(roll)) + (right.y * std::sin(roll)),
                    .z = up.z * std::cos(roll)};
  pose.vertical_fov = kFovRadians;
  pose.near_plane = kNearPlane;
  return pose;
}

bool IsClose(float left, float right) {
  return std::abs(left - right) < kTolerance;
}

bool RoundTrips(const multiverse::gta5::Rotation& angles) {
  const std::optional<multiverse::gta5::CameraShot> shot =
      multiverse::gta5::ShotOf(PoseOf(angles));
  const bool is_right =
      shot && IsClose(shot->rotation.pitch, angles.pitch) &&
      IsClose(shot->rotation.roll, angles.roll) &&
      IsClose(shot->rotation.yaw, angles.yaw) &&
      IsClose(shot->position.x, multiverse::gta5::kDoorwayAnchor.x);
  if (!is_right) {
    std::printf("FAIL pitch %.1f roll %.1f yaw %.1f\n", angles.pitch,
                angles.roll, angles.yaw);
  }

  return is_right;
}

}  // namespace

int main() {
  bool is_passing = true;
  for (const multiverse::gta5::Rotation& angles :
       {multiverse::gta5::Rotation{.pitch = 0, .roll = 0, .yaw = 0},
        multiverse::gta5::Rotation{.pitch = 30, .roll = 0, .yaw = 90},
        multiverse::gta5::Rotation{.pitch = -45, .roll = 20, .yaw = -135},
        multiverse::gta5::Rotation{.pitch = 10, .roll = -170, .yaw = 179},
        multiverse::gta5::Rotation{.pitch = 90, .roll = 0, .yaw = 60},
        multiverse::gta5::Rotation{.pitch = -90, .roll = 0, .yaw = -60}}) {
    is_passing = RoundTrips(angles) && is_passing;
  }

  const bool is_rejecting_empty = !multiverse::gta5::ShotOf(bridge::Pose{});
  if (!is_rejecting_empty) {
    std::printf("FAIL an empty pose made a camera\n");
  }

  is_passing = is_passing && is_rejecting_empty;
  std::printf("%s\n", is_passing ? "camera math: ok" : "camera math: FAILED");
  return is_passing ? 0 : 1;
}
