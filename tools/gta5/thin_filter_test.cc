// The doorway's thin-object filter, without a game.
#include "portal/thin_filter.h"

#include <array>
#include <cstdio>

int main() {
  // A pole, then a wall's edge, then a slope.
  std::array<float, 16> row = {1, 1, 9, 9, 1, 1, 5, 5, 5, 6, 7, 8, 8, 8, 8, 8};
  const std::array<float, 16> wanted = {1, 1, 1, 1, 1, 1, 5, 5,
                                        5, 6, 7, 8, 8, 8, 8, 8};
  multiverse::portal::RemoveThin(row, 16, 2);
  const bool is_right = row == wanted;
  std::puts(is_right ? "thin filter: ok" : "thin filter: FAILED");
  return is_right ? 0 : 1;
}
