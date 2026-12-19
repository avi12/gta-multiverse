// How far the peer's scenery is from one of the host's cameras, as a grid of
// rays, shared so the host can draw the peer's picture as a surface.
#ifndef GTA_MULTIVERSE_SRC_BRIDGE_DEPTH_BLOCK_H_
#define GTA_MULTIVERSE_SRC_BRIDGE_DEPTH_BLOCK_H_

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace bridge {

inline constexpr wchar_t kDepthName[] = L"Local\\gta_multiverse_depth_v8";
inline constexpr int kDepthColumns = 160;
inline constexpr int kDepthRows = 90;
inline constexpr std::size_t kDepthCells =
    std::size_t{kDepthColumns} * std::size_t{kDepthRows};

// How much wider than the camera the rays spread, so that a turn made while
// they are on their way stays covered.
inline constexpr float kDepthMargin = 1.25F;

// Rows run from the top, and the outermost rays lie on the widened edges.
struct DepthBlock {
  // Odd while it is written, 0 before the first one.
  std::atomic<std::uint32_t> sequence;
  std::uint32_t reserved;
  std::uint64_t frame_id;  // The host frame whose camera the rays left from.
  // Along the camera's forward axis; 0 where a ray met nothing.
  float metres[kDepthCells];
};

}  // namespace bridge

#endif  // GTA_MULTIVERSE_SRC_BRIDGE_DEPTH_BLOCK_H_
