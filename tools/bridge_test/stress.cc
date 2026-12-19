// The free-running phase: tearing would show as a picture whose rows differ
// or a pose whose fields disagree.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <vector>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "bridge_test/report.h"
#include "bridge_test/roles.h"

namespace bridge_test {
namespace {

constexpr double kStressMs = 2000.0;
// Tells stress frames from the lockstep ones still in the channel.
constexpr std::uint64_t kFirstFrame = 1'000'000;
constexpr std::uint64_t kByteValues = 256;
constexpr double kBytesPerGigabyte = 1e9;
constexpr double kMillisecondsPerSecond = 1000.0;

struct Counts {
  std::uint64_t written = 0;
  std::uint64_t read = 0;
  std::uint64_t torn = 0;
  std::uint64_t last_read = 0;
};

void WriteOne(const bridge::SharedRegion& region, bridge::Side self,
              Counts& counts) {
  const std::uint64_t frame_id = kFirstFrame + counts.written;
  bridge::Channel& channel = region.ChannelOf(self);
  bridge::WritePose(channel, MakePose(frame_id));
  const std::uint32_t slot = bridge::BeginPicture(channel);
  std::memset(region.Pixels(self, slot),
              static_cast<int>(frame_id % kByteValues), bridge::kSlotBytes);
  Publish(region, self, slot, {.frame_id = frame_id});
  ++counts.written;
}

bool IsFilledWith(const std::byte* pixels, std::uint64_t frame_id) {
  const std::vector<std::byte> expected(
      kPitch, static_cast<std::byte>(frame_id % kByteValues));
  for (std::uint32_t i_row = 0; i_row < kHeight; ++i_row) {
    const bool is_different =
        std::memcmp(pixels + (std::size_t{i_row} * kPitch), expected.data(),
                    kPitch) != 0;
    if (is_different) {
      return false;
    }
  }

  return true;
}

void ReadOne(const bridge::SharedRegion& region, bridge::Side other,
             Counts& counts) {
  bridge::Channel& channel = region.ChannelOf(other);
  const std::optional<bridge::Pose> pose = bridge::ReadPose(channel);
  const bool is_stress_pose = pose && pose->frame_id >= kFirstFrame;
  const bool is_torn_pose = is_stress_pose && !IsPoseOf(*pose, pose->frame_id);
  if (is_torn_pose) {
    ++counts.torn;
  }

  const std::optional<std::uint32_t> slot = bridge::AcquirePicture(channel);
  if (!slot) {
    return;
  }

  const std::uint64_t frame_id = channel.pictures[*slot].frame_id;
  const bool is_new = frame_id >= kFirstFrame && frame_id != counts.last_read;
  if (is_new) {
    if (!IsFilledWith(region.Pixels(other, *slot), frame_id)) {
      ++counts.torn;
    }

    counts.last_read = frame_id;
    ++counts.read;
  }

  bridge::ReleasePicture(channel);
}

}  // namespace

bool RunStress(const bridge::SharedRegion& region, bridge::Side self) {
  const bool is_host = self == bridge::Side::kHost;
  const bridge::Side other =
      is_host ? bridge::Side::kPeer : bridge::Side::kHost;
  Counts counts;
  const std::uint64_t start = Ticks();
  bool is_running = true;
  while (is_running) {
    WriteOne(region, self, counts);
    ReadOne(region, other, counts);
    is_running = MillisecondsSince(start) < kStressMs;
  }

  const double seconds = MillisecondsSince(start) / kMillisecondsPerSecond;
  const double gigabytes = static_cast<double>(counts.written + counts.read) *
                           static_cast<double>(bridge::kSlotBytes) /
                           kBytesPerGigabyte;
  std::printf(
      "%s stress: %llu written, %llu read, %llu torn, %.1f GB/s touched\n",
      is_host ? "x86" : "x64", static_cast<unsigned long long>(counts.written),
      static_cast<unsigned long long>(counts.read),
      static_cast<unsigned long long>(counts.torn), gigabytes / seconds);
  const bool has_exchanged = counts.written > 0 && counts.read > 0;
  if (!has_exchanged) {
    return Fail("the stress phase exchanged no pictures");
  }

  return counts.torn == 0 || Fail("a pose or picture was torn");
}

}  // namespace bridge_test
