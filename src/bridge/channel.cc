// The seqlock and triple buffer. The slot choice relies on the sequentially
// consistent default order of latest_slot and reading_slot.
#include "bridge/channel.h"

#include <atomic>
#include <cstdint>
#include <cstring>
#include <optional>

#include "bridge/protocol.h"

namespace bridge {
namespace {

// A pose write is well under a microsecond; more retries mean a dead writer.
constexpr int kReadAttempts = 1000;

}  // namespace

void WritePose(Channel& channel, const Pose& pose) {
  // `| 1` recovers from a writer that died half way through.
  const std::uint32_t writing =
      channel.pose_sequence.load(std::memory_order_relaxed) | 1U;
  channel.pose_sequence.store(writing, std::memory_order_relaxed);
  std::atomic_thread_fence(std::memory_order_release);
  std::memcpy(&channel.pose, &pose, sizeof(Pose));
  channel.pose_sequence.store(writing + 1, std::memory_order_release);
}

std::optional<Pose> ReadPose(const Channel& channel) {
  for (int i_attempt = 0; i_attempt < kReadAttempts; ++i_attempt) {
    const std::uint32_t before =
        channel.pose_sequence.load(std::memory_order_acquire);
    const bool is_empty = before == 0;
    if (is_empty) {
      return std::nullopt;
    }

    Pose pose{};
    std::memcpy(&pose, &channel.pose, sizeof(Pose));
    std::atomic_thread_fence(std::memory_order_acquire);
    const std::uint32_t after =
        channel.pose_sequence.load(std::memory_order_relaxed);
    const bool is_whole = (before & 1U) == 0 && before == after;
    if (is_whole) {
      return pose;
    }
  }

  return std::nullopt;
}

std::uint32_t BeginPicture(const Channel& channel) {
  const std::uint32_t latest = channel.latest_slot.load();
  const std::uint32_t reading = channel.reading_slot.load();
  std::uint32_t slot = 0;
  bool is_taken = true;
  while (is_taken) {
    is_taken = slot + 1 == latest || slot + 1 == reading;
    slot += is_taken ? 1U : 0U;
  }

  return slot;
}

void PublishPicture(Channel& channel, std::uint32_t slot) {
  channel.latest_slot.store(slot + 1);
}

std::optional<std::uint32_t> AcquirePicture(Channel& channel) {
  std::uint32_t latest = channel.latest_slot.load();
  while (true) {
    // The other process is not trusted to index our memory.
    const bool is_valid = latest != 0 && latest <= kSlotCount;
    if (!is_valid) {
      return std::nullopt;
    }

    channel.reading_slot.store(latest);
    const std::uint32_t current = channel.latest_slot.load();
    const bool is_held = current == latest;
    if (is_held) {
      return latest - 1;
    }

    latest = current;
  }
}

void ReleasePicture(Channel& channel) {
  channel.reading_slot.store(0);
}

}  // namespace bridge
