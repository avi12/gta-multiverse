#include "portal/picture_lag.h"

#include <algorithm>
#include <cmath>

#include "core/files/log.h"

namespace multiverse::portal {
namespace {

// Metres, or parts of a unit vector, within which two cameras are one.
constexpr float kSameCamera = 0.002f;

bool IsNear(const core::Vector3& one, const core::Vector3& other) {
  const float apart =
      std::hypot(one.x - other.x, one.y - other.y, one.z - other.z);
  return apart < kSameCamera;
}

bool IsSame(const core::View& one, const core::View& other) {
  const bool is_placed_alike = IsNear(one.position, other.position);
  const bool is_turned_alike = IsNear(one.forward, other.forward);
  return is_placed_alike && is_turned_alike;
}

}  // namespace

void PictureLag::Requested(const core::View& view) {
  std::shift_right(requests_.begin(), requests_.end(), 1);
  requests_.front() = view;
  count_ = std::min(count_ + 1, kRemembered);
}

void PictureLag::Drawn(const core::View& view) {
  for (std::size_t i = 0; i < count_; ++i) {
    if (!IsSame(requests_.at(i), view)) {
      continue;
    }
    const std::size_t i_neighbour = i == 0 ? 1 : i - 1;
    const bool is_telling =
        i_neighbour < count_ && !IsSame(requests_.at(i_neighbour), view);
    // The picture is shown on the frame after it is drawn.
    const int measured = static_cast<int>(i) + 1;
    const bool is_news = is_telling && measured != frames_;
    if (is_news) {
      frames_ = measured;
      core::Log("portals: the host's picture is %d frames behind", frames_);
    }
    return;
  }
}

}  // namespace multiverse::portal
