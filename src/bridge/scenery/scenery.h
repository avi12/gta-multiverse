// The shape of the peer's street around its end of the doorway, so that the host
// can redraw a late picture correctly from wherever its camera is by then. A
// grid of the points seen from just above the doorway's floor, all around.
#ifndef BRIDGE_SCENERY_SCENERY_H_
#define BRIDGE_SCENERY_SCENERY_H_

#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>

#include "bridge/shared_region.h"

namespace bridge {

inline constexpr wchar_t kSceneryName[] = L"Local\\gta_multiverse_scenery_v1";
// Columns go once round, the last repeating the first; rows go bottom to top.
inline constexpr int kSceneryColumns = 193;
inline constexpr int kSceneryRows = 64;
inline constexpr int kSceneryPoints = kSceneryColumns * kSceneryRows;
inline constexpr std::size_t kScenerySlots = 2;
// The points are seen from this high above the doorway floor, in metres.
inline constexpr float kSceneryEyeHeight = 2.0F;

struct SceneryPoint {
  float x, y, z;  // From the doorway floor, in the host's axes.
};

// One writer. `scans` counts completed ones; the newest is in slot
// `scans % kScenerySlots` and the writer fills the other.
struct SceneryLayout {
  std::atomic<std::uint32_t> scans;
  SceneryPoint points[kScenerySlots][kSceneryPoints];
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

// The mapping, made by the writer (`is_writer`) and only opened by the reader.
class SceneryMapping {
 public:
  // False while it cannot be had: for a reader, until the writer has made it.
  bool Open(bool is_writer) {
    if (view_) {
      return true;
    }
    mapping_.reset(is_writer
                       ? CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr,
                                            PAGE_READWRITE, 0,
                                            sizeof(SceneryLayout), kSceneryName)
                       : OpenFileMappingW(FILE_MAP_READ, FALSE, kSceneryName));
    if (!mapping_) {
      return false;
    }
    view_.reset(MapViewOfFile(mapping_.get(),
                              is_writer ? FILE_MAP_WRITE : FILE_MAP_READ, 0, 0,
                              sizeof(SceneryLayout)));
    return view_ != nullptr;
  }

  // Only after Open returned true.
  [[nodiscard]] SceneryLayout& Layout() const {
    return *static_cast<SceneryLayout*>(view_.get());
  }

 private:
  UniqueHandle mapping_;
  std::unique_ptr<void, ViewUnmapper> view_;
};

}  // namespace bridge

#endif  // BRIDGE_SCENERY_SCENERY_H_
