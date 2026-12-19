// A dilation along rows only: up and down, the ground's own slope would grow.
#include "portal/widen_near.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace multiverse::portal {

void WidenNear(std::span<float> nearness, int columns, int radius) {
  const auto width = static_cast<std::size_t>(columns);
  std::vector<float> before(width);
  for (std::size_t i_start = 0; i_start + width <= nearness.size();
       i_start += width) {
    const std::span<float> row = nearness.subspan(i_start, width);
    std::ranges::copy(row, before.begin());
    for (int i = 0; i < columns; ++i) {
      const auto from = before.begin() + std::max(i - radius, 0);
      const auto to = before.begin() + std::min(i + radius + 1, columns);
      row[static_cast<std::size_t>(i)] = *std::max_element(from, to);
    }
  }
}

}  // namespace multiverse::portal
