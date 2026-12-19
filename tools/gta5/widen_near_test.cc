// The doorway's widening of near things, without a game.
#include "portal/widen_near.h"

#include <array>
#include <cstdio>

int main() {
  // A level row with a leaning pole in it, then a level row.
  std::array<float, 14> grid = {1, 1, 1, 9, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2};
  const std::array<float, 14> wanted = {1, 9, 9, 9, 9, 9, 1,
                                        2, 2, 2, 2, 2, 2, 2};
  multiverse::portal::WidenNear(grid, 7, 2);
  const bool is_right = grid == wanted;
  std::puts(is_right ? "widen near: ok" : "widen near: FAILED");
  return is_right ? 0 : 1;
}
