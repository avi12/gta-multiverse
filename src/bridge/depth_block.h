// How far the peer's scenery is from one of the host's cameras, as a grid of
// rays, shared so the host can draw the peer's picture as a surface.
#ifndef GTA_MULTIVERSE_SRC_BRIDGE_DEPTH_BLOCK_H_
#define GTA_MULTIVERSE_SRC_BRIDGE_DEPTH_BLOCK_H_

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace bridge {

inline constexpr wchar_t kDepthName[] = L"Local\\gta_multiverse_depth_v7";
inline constexpr int kDepthColumns = 96;
inline constexpr int kDepthRows = 54;
inline constexpr std::size_t kDepthCells =
    std::size_t{kDepthColumns} * std::size_t{kDepthRows};

// Rows run from the top, and the outermost rays lie on the picture's edges.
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
