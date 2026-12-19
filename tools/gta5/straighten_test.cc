// The doorway's pole straightening, without a game.
#include "portal/straighten.h"

#include <array>
#include <cstddef>
#include <cstdio>

namespace {

constexpr int kColumns = 16;
constexpr int kRows = 12;
constexpr float kBehind = 100.0F;

}  // namespace

int main() {
  // A leaning pole, about 10 metres away but measured unevenly, with a gap.
  std::array<float, std::size_t{kColumns} * kRows> metres = {};
  metres.fill(kBehind);
  for (int i_row = 0; i_row < kRows; ++i_row) {
    const bool is_gap = i_row == 5;
    if (!is_gap) {
      const int column = 7 + (i_row / 6);
      metres[static_cast<std::size_t>((i_row * kColumns) + column)] =
          i_row % 3 == 0 ? 9.0F : 10.0F;
    }
  }
  multiverse::portal::StraightenThin(metres, kColumns);
  bool is_right = metres[0] == kBehind && metres[kColumns - 1] == kBehind;
  for (int i_row = 0; i_row < kRows; ++i_row) {
    const float here = metres[static_cast<std::size_t>((i_row * kColumns) + 7)];
    is_right = is_right && here > 9.9F && here < 10.1F;
  }
  std::puts(is_right ? "straighten: ok" : "straighten: FAILED");
  return is_right ? 0 : 1;
}
