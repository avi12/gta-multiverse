// Measures the scenery with rays, a few milliseconds a frame, and shares each
// finished grid. Script thread only.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_SCAN_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_SCAN_H_

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "bridge/depth_block.h"
#include "bridge/protocol.h"
#include "plugins/gta5/depth/rays.h"

namespace multiverse::gta5 {

class DepthScan {
 public:
  DepthScan();
  ~DepthScan();
  DepthScan(const DepthScan&) = delete;
  DepthScan& operator=(const DepthScan&) = delete;
  DepthScan(DepthScan&&) = delete;
  DepthScan& operator=(DepthScan&&) = delete;

  // Carries on the grid in hand, or starts one from `pose`.
  void Step(const bridge::Pose& pose);

 private:
  void Publish();

  HANDLE mapping_ = nullptr;
  bridge::DepthBlock* block_ = nullptr;
  std::array<float, bridge::kDepthCells> metres_ = {};
  RayFan fan_ = {};
  std::uint64_t frame_id_ = 0;
  std::size_t next_cell_ = 0;
  ULONGLONG started_ms_ = 0;
  ULONGLONG logged_ms_ = 0;
};

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_DEPTH_SCAN_H_
