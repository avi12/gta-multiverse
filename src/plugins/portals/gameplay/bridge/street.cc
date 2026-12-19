// Placing the scanned points, and keeping thin things in one piece.
#include "plugins/portals/gameplay/bridge/street.h"

#include <algorithm>
#include <vector>

namespace multiverse::portals {
namespace {

// A neighbour this much nearer, as a share of the distance, is another object.
constexpr float kNearerShare = 0.75f;

// From where the scan was made to a scanned point.
core::Vector3 WayTo(const bridge::SceneryPoint& point) {
  return {point.x, point.y, point.z - bridge::kSceneryEyeHeight};
}

// How far to draw the point at `index`: its own distance, or that of a much
// nearer point beside it.
float KeptDistance(const bridge::SceneryPoint* scan, int index) {
  const float distance = core::Length(WayTo(scan[index]));
  const int column = index % bridge::kSceneryColumns;
  const int left = column == 0 ? index : index - 1;
  const bool is_last = column == bridge::kSceneryColumns - 1;
  const int right = is_last ? index : index + 1;
  float kept = distance;
  for (const int beside : {left, right}) {
    const float other = core::Length(WayTo(scan[beside]));
    const bool is_much_nearer = other < distance * kNearerShare;
    if (is_much_nearer) {
      kept = std::min(kept, other);
    }
  }
  return kept;
}

}  // namespace

void PlaceStreet(const bridge::SceneryPoint* scan, const core::Vector3& floor,
                 std::vector<core::Vector3>& placed) {
  const core::Vector3 eye =
      core::Add(floor, {0.0f, 0.0f, bridge::kSceneryEyeHeight});
  placed.clear();
  for (int i = 0; i < bridge::kSceneryPoints; ++i) {
    const core::Vector3 way = WayTo(scan[i]);
    const float share = KeptDistance(scan, i) / core::Length(way);
    placed.push_back(core::Add(eye, core::Scale(way, share)));
  }
}

}  // namespace multiverse::portals
