// Works on nearness, one over metres, where the sky is 0 and nearer is more.
// Thin cells are those a sideways opening would remove. Touching ones make one
// thing, which takes their median over every row it spans.
#include "portal/straighten.h"

#include <algorithm>
#include <cstddef>
#include <span>
#include <vector>

namespace multiverse::portal {
namespace {

// Things up to twice this many cells wide are thin.
constexpr int kThinRadius = 3;
// How much nearer than its surroundings a thin thing is.
constexpr float kStandsOut = 1.25F;
constexpr float kLeastStep = 0.0001F;
// Cells this far apart up and down, or sideways, are the same thing.
constexpr int kJoinRows = 6;
constexpr int kJoinColumns = 2;
// Shorter things are clutter, not poles.
constexpr int kLeastRows = 6;
// The margin that moves with a thing, to each side.
constexpr int kMargin = 2;

struct Cell {
  int column;
  int row;
};

struct Grid {
  int columns;
  int rows;

  [[nodiscard]] std::size_t At(const Cell& cell) const {
    return static_cast<std::size_t>(cell.row) *
               static_cast<std::size_t>(columns) +
           static_cast<std::size_t>(cell.column);
  }

  [[nodiscard]] Cell CellOf(std::size_t index) const {
    const int at_index = static_cast<int>(index);
    return {at_index % columns, at_index / columns};
  }
};

// What `pick` chooses within `radius` cells to either side of each cell.
template <typename Pick>
std::vector<float> Sideways(const Grid& grid, const std::vector<float>& source,
                            int radius, Pick pick) {
  std::vector<float> target(source.size());
  for (std::size_t i = 0; i < source.size(); ++i) {
    const Cell here = grid.CellOf(i);
    const int last = std::min(here.column + radius, grid.columns - 1);
    float chosen = source[i];
    for (int i_near = std::max(here.column - radius, 0); i_near <= last;
         ++i_near) {
      chosen = pick(chosen, source[grid.At({i_near, here.row})]);
    }
    target[i] = chosen;
  }
  return target;
}

float Smaller(float left, float right) {
  return std::min(left, right);
}

float Larger(float left, float right) {
  return std::max(left, right);
}

std::vector<bool> ThinCells(const Grid& grid,
                            const std::vector<float>& nearness) {
  const std::vector<float> opened =
      Sideways(grid, Sideways(grid, nearness, kThinRadius, Smaller),
               kThinRadius, Larger);
  std::vector<bool> is_thin(nearness.size());
  for (std::size_t i = 0; i < nearness.size(); ++i) {
    is_thin[i] = nearness[i] > opened[i] * kStandsOut + kLeastStep;
  }
  return is_thin;
}

// The cells close enough to `from` to be part of the same thing.
std::vector<Cell> Around(const Grid& grid, const Cell& from) {
  const int left = std::max(from.column - kJoinColumns, 0);
  const int right = std::min(from.column + kJoinColumns, grid.columns - 1);
  const int top = std::max(from.row - kJoinRows, 0);
  const int bottom = std::min(from.row + kJoinRows, grid.rows - 1);
  std::vector<Cell> around;
  for (int i_row = top; i_row <= bottom; ++i_row) {
    for (int i = left; i <= right; ++i) {
      around.push_back({i, i_row});
    }
  }
  return around;
}

// Takes `cell` into `thing` if it is thin and not yet in one.
void Take(const Grid& grid, const Cell& cell, const std::vector<bool>& is_thin,
          std::vector<bool>& is_taken, std::vector<Cell>& thing) {
  const std::size_t index = grid.At(cell);
  const bool is_new = is_thin[index] && !is_taken[index];
  if (is_new) {
    is_taken[index] = true;
    thing.push_back(cell);
  }
}

// The thin cells of the thing `seed` belongs to, marking them as taken.
std::vector<Cell> Gather(const Grid& grid, const Cell& seed,
                         const std::vector<bool>& is_thin,
                         std::vector<bool>& is_taken) {
  std::vector<Cell> thing;
  Take(grid, seed, is_thin, is_taken, thing);
  // Grows while it is walked.
  for (std::size_t i = 0; i < thing.size(); ++i) {
    for (const Cell& near : Around(grid, thing[i])) {
      Take(grid, near, is_thin, is_taken, thing);
    }
  }
  return thing;
}

// Marks in `ribbon` the whole height of `thing` with its median nearness.
void Stand(const Grid& grid, std::vector<Cell> thing,
           const std::vector<float>& nearness, std::vector<float>& ribbon) {
  std::ranges::sort(thing, {}, [&grid](const Cell& cell) {
    return grid.At(cell);
  });
  std::vector<int> rows;
  std::vector<float> values;
  for (const Cell& cell : thing) {
    values.push_back(nearness[grid.At(cell)]);
    const bool is_new_row = rows.empty() || rows.back() != cell.row;
    if (is_new_row) {
      rows.push_back(cell.row);
    }
  }
  const bool is_clutter = static_cast<int>(rows.size()) < kLeastRows;
  if (is_clutter) {
    return;
  }
  const auto middle =
      values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
  std::ranges::nth_element(values, middle);
  const float median = *middle;
  for (int i_row = rows.front(); i_row <= rows.back(); ++i_row) {
    // Across a gap, the thing is as wide as in the closest row it was hit in.
    const int closest = *std::ranges::min_element(rows, {}, [i_row](int row) {
      return std::abs(row - i_row);
    });
    const auto in_row = [closest](const Cell& cell) {
      return cell.row == closest;
    };
    const auto first = std::ranges::find_if(thing, in_row);
    const auto end = std::find_if_not(first, thing.end(), in_row);
    for (int i = first->column; i <= (end - 1)->column; ++i) {
      ribbon[grid.At({i, i_row})] = median;
    }
  }
}

}  // namespace

void StraightenThin(std::span<float> metres, int columns) {
  const Grid grid = {columns, static_cast<int>(metres.size()) / columns};
  std::vector<float> nearness(metres.size());
  std::ranges::transform(metres, nearness.begin(), [](float away) {
    const bool is_sky = away <= 0.0F;
    return is_sky ? 0.0F : 1.0F / away;
  });
  const std::vector<bool> is_thin = ThinCells(grid, nearness);
  std::vector<bool> is_taken(nearness.size());
  std::vector<float> ribbon(nearness.size());
  for (std::size_t i = 0; i < nearness.size(); ++i) {
    const bool is_seed = is_thin[i] && !is_taken[i];
    if (is_seed) {
      Stand(grid, Gather(grid, grid.CellOf(i), is_thin, is_taken), nearness,
            ribbon);
    }
  }
  const std::vector<float> widened = Sideways(grid, ribbon, kMargin, Larger);
  for (std::size_t i = 0; i < metres.size(); ++i) {
    // The thing's own cells agree with each other even where they read nearer.
    const bool is_own = is_thin[i] && ribbon[i] > 0.0F;
    const bool is_covered = widened[i] > nearness[i];
    const bool is_changed = is_own || is_covered;
    if (is_changed) {
      metres[i] = 1.0F / (is_own ? ribbon[i] : widened[i]);
    }
  }
}

}  // namespace multiverse::portal
