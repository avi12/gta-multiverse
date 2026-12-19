// A morphological opening: the smallest around each cell, then the largest of
// those.
#include "portal/thin_filter.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace multiverse::portal {
namespace {

// Writes to `target` what `pick` chooses within `radius` of each cell of `source`.
template <typename Pick>
void Sweep(std::span<const float> source, std::span<float> target, int radius,
           Pick pick) {
  const int last = static_cast<int>(source.size()) - 1;
  for (int i = 0; i <= last; ++i) {
    const int from = std::max(i - radius, 0);
    const int to = std::min(i + radius, last);
    float chosen = source[static_cast<std::size_t>(from)];
    for (int i_near = from + 1; i_near <= to; ++i_near) {
      chosen = pick(chosen, source[static_cast<std::size_t>(i_near)]);
    }
    target[static_cast<std::size_t>(i)] = chosen;
  }
}

}  // namespace

void RemoveThin(std::span<float> nearness, int columns, int radius) {
  const auto width = static_cast<std::size_t>(columns);
  std::vector<float> smallest(width);
  for (std::size_t i_start = 0; i_start + width <= nearness.size();
       i_start += width) {
    const std::span<float> row = nearness.subspan(i_start, width);
    Sweep(row, smallest, radius, [](float left, float right) {
      return std::min(left, right);
    });
    Sweep(smallest, row, radius, [](float left, float right) {
      return std::max(left, right);
    });
  }
}

}  // namespace multiverse::portal
