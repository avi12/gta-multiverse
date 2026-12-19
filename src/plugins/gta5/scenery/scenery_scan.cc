// The rays behind SceneryScan.
#include "plugins/gta5/scenery/scenery_scan.h"

#include <windows.h>

#include <cmath>
#include <cstdint>
#include <numbers>

#include "core/files/log.h"
#include "natives.h"
#include "plugins/gta5/camera_math.h"

namespace multiverse::gta5 {
namespace {

constexpr int kRaysPerFrame = 256;
// Where the rays start, above the doorway floor, in metres.
constexpr float kEyeHeight = 2.0F;
// Anything further, the sky included, counts as this far: metres.
constexpr float kReach = 200.0F;
constexpr float kLowestPitch = -0.8F;  // Radians.
constexpr float kHighestPitch = 0.8F;
// The map and its fixed objects; cars and people move, so they are left out.
constexpr int kRayFlags = 1 | 16;
constexpr int kRayReady = 2;

// The unit direction of a grid point.
bridge::SceneryPoint Direction(int point) {
  const int column = point % bridge::kSceneryColumns;
  const int row = point / bridge::kSceneryColumns;
  const float yaw = 2.0F * std::numbers::pi_v<float> *
                    static_cast<float>(column) /
                    static_cast<float>(bridge::kSceneryColumns - 1);
  const float pitch = std::lerp(
      kLowestPitch, kHighestPitch,
      static_cast<float>(row) / static_cast<float>(bridge::kSceneryRows - 1));
  return {std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw),
          std::sin(pitch)};
}

// The grid being filled.
bridge::SceneryPoint* Filling(bridge::SceneryLayout& layout) {
  const std::uint32_t scans = layout.scans.load(std::memory_order_relaxed);
  return layout.points[(scans + 1) % bridge::kScenerySlots];
}

// How far along `point`'s direction the street is. The probe is synchronous:
// its result is read at once, or the game runs out of probe slots.
float Probe(int point) {
  const bridge::SceneryPoint from = {kDoorwayAnchor.x, kDoorwayAnchor.y,
                                     kDoorwayAnchor.z + kEyeHeight};
  const bridge::SceneryPoint way = Direction(point);
  const int handle = WORLDPROBE::_CAST_RAY_POINT_TO_POINT(
      from.x, from.y, from.z, from.x + (way.x * kReach),
      from.y + (way.y * kReach), from.z + (way.z * kReach), kRayFlags, 0, 7);
  BOOL has_hit = FALSE;
  Vector3 end = {};
  Vector3 normal = {};
  Entity entity = 0;
  const int status =
      WORLDPROBE::_GET_RAYCAST_RESULT(handle, &has_hit, &end, &normal, &entity);
  const bool is_struck = status == kRayReady && has_hit != FALSE;
  return is_struck ? std::hypot(end.x - from.x, end.y - from.y, end.z - from.z)
                   : kReach;
}

void Put(bridge::SceneryLayout& layout, int point, float distance) {
  const bridge::SceneryPoint way = Direction(point);
  Filling(layout)[point] = {way.x * distance, way.y * distance,
                            kEyeHeight + (way.z * distance)};
}

}  // namespace

void SceneryScan::Step() {
  if (!mapping_.Open(true)) {
    return;
  }
  const bool is_complete = next_point_ == bridge::kSceneryPoints;
  if (is_complete) {
    const std::uint32_t scans =
        mapping_.Layout().scans.fetch_add(1, std::memory_order_release);
    const bool is_first = scans == 0;
    if (is_first) {
      core::Log("gta5: street measured");
    }
    next_point_ = 0;
  }
  for (int i_ray = 0; i_ray < kRaysPerFrame; ++i_ray) {
    const bool is_all_cast = next_point_ == bridge::kSceneryPoints;
    if (is_all_cast) {
      break;
    }
    Put(mapping_.Layout(), next_point_, Probe(next_point_));
    ++next_point_;
  }
}

}  // namespace multiverse::gta5
