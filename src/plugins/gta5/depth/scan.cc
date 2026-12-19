// The rays are the game's own synchronous line tests against its collision:
// nothing here touches its graphics.
#include "plugins/gta5/depth/scan.h"

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstring>

#include "bridge/depth_block.h"
#include "bridge/protocol.h"
#include "core/files/log.h"
#include "natives.h"
#include "plugins/gta5/depth/rays.h"

namespace multiverse::gta5 {
namespace {

// The longest one frame spends on rays.
constexpr std::chrono::milliseconds kBudget{8};
constexpr float kReachMetres = 300.0F;
// The map, vehicles, people, objects and foliage.
constexpr int kSolid = 1 | 2 | 4 | 8 | 16 | 256;
constexpr int kProbeOptions = 7;
constexpr float kAspect = 16.0F / 9.0F;
constexpr ULONGLONG kLogMilliseconds = 10000;

float Measure(const RayFan& fan, std::size_t cell, Entity ignored) {
  const bridge::Vector3 end = PointOn(fan, cell, kReachMetres);
  const int probe = WORLDPROBE::_CAST_RAY_POINT_TO_POINT(
      fan.origin.x, fan.origin.y, fan.origin.z, end.x, end.y, end.z, kSolid,
      ignored, kProbeOptions);
  BOOL is_hit = FALSE;
  Vector3 at = {};
  Vector3 normal = {};
  Entity entity = 0;
  WORLDPROBE::_GET_RAYCAST_RESULT(probe, &is_hit, &at, &normal, &entity);
  const bool is_clear = is_hit == FALSE;
  if (is_clear) {
    return 0.0F;
  }
  return MetresAhead(fan, {.x = at.x, .y = at.y, .z = at.z});
}

}  // namespace

DepthScan::DepthScan() {
  mapping_ =
      CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                         sizeof(bridge::DepthBlock), bridge::kDepthName);
  const bool is_created = mapping_ != nullptr;
  if (is_created) {
    block_ = static_cast<bridge::DepthBlock*>(
        MapViewOfFile(mapping_, FILE_MAP_WRITE, 0, 0, 0));
  }
  const bool is_mapped = block_ != nullptr;
  if (!is_mapped) {
    core::Log("gta5: cannot share depth: %lu", GetLastError());
  }
}

DepthScan::~DepthScan() {
  const bool is_mapped = block_ != nullptr;
  if (is_mapped) {
    UnmapViewOfFile(block_);
  }
  const bool is_open = mapping_ != nullptr;
  if (is_open) {
    CloseHandle(mapping_);
  }
}

void DepthScan::Step(const bridge::Pose& pose) {
  const bool is_starting = next_cell_ == 0;
  if (is_starting) {
    fan_ = FanOf(pose, kAspect);
    frame_id_ = pose.frame_id;
    started_ms_ = GetTickCount64();
  }
  const Entity player = PLAYER::PLAYER_PED_ID();
  const auto deadline = std::chrono::steady_clock::now() + kBudget;
  bool is_casting = next_cell_ < metres_.size();
  while (is_casting) {
    metres_[next_cell_] = Measure(fan_, next_cell_, player);
    ++next_cell_;
    const bool has_cells = next_cell_ < metres_.size();
    const bool has_time = std::chrono::steady_clock::now() < deadline;
    is_casting = has_cells && has_time;
  }
  const bool is_done = next_cell_ == metres_.size();
  if (is_done) {
    Publish();
    next_cell_ = 0;
  }
}

void DepthScan::Publish() {
  const bool is_mapped = block_ != nullptr;
  if (!is_mapped) {
    return;
  }
  // A writer that died midway leaves the sequence odd: step over it.
  const std::uint32_t before = block_->sequence.load() | 1U;
  block_->sequence.store(before);
  std::atomic_thread_fence(std::memory_order_release);
  block_->frame_id = frame_id_;
  std::memcpy(block_->metres, metres_.data(), sizeof(block_->metres));
  block_->sequence.store(before + 1U, std::memory_order_release);

  const ULONGLONG now_ms = GetTickCount64();
  const bool is_log_due = now_ms - logged_ms_ >= kLogMilliseconds;
  if (is_log_due) {
    core::Log("gta5: depth grid took %llu ms", now_ms - started_ms_);
    logged_ms_ = now_ms;
  }
}

}  // namespace multiverse::gta5
