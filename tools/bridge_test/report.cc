// Timing, printing and the verifiable test pose.
#include "bridge_test/report.h"

#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <numeric>
#include <string>
#include <vector>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"

namespace bridge_test {
namespace {

constexpr double kMillisecondsPerSecond = 1000.0;
constexpr std::size_t kPercent = 100;
constexpr std::size_t kMedian = 50;
constexpr std::size_t kTail = 99;
// Frame numbers below this survive the trip through a float.
constexpr std::uint64_t kFloatExact = 1U << 24U;

}  // namespace

std::uint64_t Ticks() {
  LARGE_INTEGER now;
  QueryPerformanceCounter(&now);
  return static_cast<std::uint64_t>(now.QuadPart);
}

double MillisecondsSince(std::uint64_t start_ticks) {
  LARGE_INTEGER frequency;
  QueryPerformanceFrequency(&frequency);
  return static_cast<double>(Ticks() - start_ticks) * kMillisecondsPerSecond /
         static_cast<double>(frequency.QuadPart);
}

bool Fail(const std::string& what) {
  std::printf("FAIL: %s\n", what.c_str());
  return false;
}

bool Check(HRESULT result, const char* what) {
  if (SUCCEEDED(result)) {
    return true;
  }

  std::printf("FAIL: %s returned 0x%08lX\n", what,
              static_cast<unsigned long>(result));
  return false;
}

void Samples::Print(const char* name) const {
  if (values_.empty()) {
    return;
  }

  std::vector<double> sorted = values_;
  std::ranges::sort(sorted);
  const double mean = std::accumulate(sorted.begin(), sorted.end(), 0.0) /
                      static_cast<double>(sorted.size());
  std::printf("  %-34s mean %6.2f  p50 %6.2f  p99 %6.2f ms\n", name, mean,
              sorted[sorted.size() * kMedian / kPercent],
              sorted[sorted.size() * kTail / kPercent]);
}

bridge::Pose MakePose(std::uint64_t frame_id) {
  const float value = static_cast<float>(frame_id % kFloatExact);
  const bridge::Vector3 vector{.x = value, .y = value, .z = value};
  return {.frame_id = frame_id,
          .timestamp_ticks = Ticks(),
          .camera_position = vector,
          .camera_right = vector,
          .camera_up = vector,
          .camera_forward = vector,
          .player_position = vector,
          .player_heading = value,
          .vertical_fov = value,
          .near_plane = value,
          .far_plane = value,
          .crossings = 0};
}

bool IsPoseOf(const bridge::Pose& pose, std::uint64_t frame_id) {
  const float value = static_cast<float>(frame_id % kFloatExact);
  return pose.frame_id == frame_id && pose.camera_position.x == value &&
         pose.camera_forward.z == value && pose.player_position.y == value &&
         pose.far_plane == value;
}

void Publish(const bridge::SharedRegion& region, bridge::Side writer,
             std::uint32_t slot, const bridge::PictureInfo& frame) {
  bridge::Channel& channel = region.ChannelOf(writer);
  bridge::PictureInfo& info = channel.pictures[slot];
  info = frame;
  info.timestamp_ticks = Ticks();
  info.width = kWidth;
  info.height = kHeight;
  info.pitch = kPitch;
  bridge::PublishPicture(channel, slot);
  region.Signal(writer);
}

}  // namespace bridge_test
