// The depth grid's rays, without the game.
#include "plugins/gta5/depth/rays.h"

#include <cmath>
#include <cstddef>
#include <cstdio>

#include "bridge/depth_block.h"
#include "bridge/protocol.h"

namespace {

constexpr float kTolerance = 0.001F;

bool IsNear(float left, float right) {
  return std::abs(left - right) < kTolerance;
}

}  // namespace

int main() {
  // Looking north with a right angle of view, up and down.
  const bridge::Pose pose = {.camera_up = {.x = 0.0F, .y = 0.0F, .z = 2.0F},
                             .camera_forward = {.x = 0.0F, .y = 3.0F},
                             .vertical_fov = 1.5707964F};
  const multiverse::gta5::RayFan fan = multiverse::gta5::FanOf(pose, 2.0F);
  constexpr float kAway = 10.0F;
  const bridge::Vector3 top_left = multiverse::gta5::PointOn(fan, 0, kAway);
  const bridge::Vector3 bottom_right =
      multiverse::gta5::PointOn(fan, bridge::kDepthCells - 1, kAway);
  const bool is_left = IsNear(top_left.x - fan.origin.x, -20.0F);
  const bool is_high = IsNear(top_left.z - fan.origin.z, 10.0F);
  const bool is_right = IsNear(bottom_right.x - fan.origin.x, 20.0F);
  const bool is_low = IsNear(bottom_right.z - fan.origin.z, -10.0F);
  const bool is_measured =
      IsNear(multiverse::gta5::MetresAhead(fan, bottom_right), kAway);
  const bool is_right_fan =
      is_left && is_high && is_right && is_low && is_measured;
  std::puts(is_right_fan ? "rays: ok" : "rays: FAILED");
  return is_right_fan ? 0 : 1;
}
