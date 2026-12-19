// The pose history and the triple-buffer publish.
#include "capture/publisher.h"

#include <windows.h>

#include <cstdint>
#include <optional>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "capture/scaler.h"
#include "capture/window_capture.h"

namespace capture {
namespace {

// The host expects a picture at least every two seconds.
constexpr std::uint64_t kKeepAliveMs = 1000;
constexpr std::uint64_t kMsPerSecond = 1000;

std::uint64_t Now() {
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);
  return static_cast<std::uint64_t>(now.QuadPart);
}

std::uint64_t TicksOf(std::uint64_t milliseconds) {
  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  return milliseconds * static_cast<std::uint64_t>(frequency.QuadPart) /
         kMsPerSecond;
}

}  // namespace

Publisher::Publisher(const bridge::SharedRegion& region, DWORD pose_delay_ms)
    : region_(&region),
      delay_ticks_(TicksOf(pose_delay_ms)),
      keep_alive_ticks_(TicksOf(kKeepAliveMs)) {
}

void Publisher::SamplePose() {
  // The peer's own pose: the host frame the game's camera shows.
  const std::optional<bridge::Pose> pose =
      bridge::ReadPose(region_->ChannelOf(bridge::Side::kPeer));
  const bool is_new = pose && pose->frame_id != samples_[newest_].frame_id;
  if (is_new) {
    newest_ = (newest_ + 1) % kSamples;
    samples_[newest_] = {.frame_id = pose->frame_id, .seen_ticks = Now()};
  }
}

std::uint64_t Publisher::PoseAt(std::uint64_t ticks) const {
  std::uint64_t frame_id = 0;
  for (std::size_t i = 0; i < kSamples; ++i) {
    const Sample& sample = samples_[(newest_ + kSamples - i) % kSamples];
    const bool is_recorded = sample.seen_ticks != 0;
    if (!is_recorded) {
      break;
    }

    // With nothing old enough, the oldest is the closest.
    frame_id = sample.frame_id;
    const bool is_old_enough = sample.seen_ticks <= ticks;
    if (is_old_enough) {
      break;
    }
  }

  return frame_id;
}

void Publisher::Publish(Scaler& scaler, const Frame& frame) {
  SamplePose();
  const std::uint64_t answered = PoseAt(Now() - delay_ticks_);
  const std::uint32_t slot =
      bridge::BeginPicture(region_->ChannelOf(bridge::Side::kPeer));
  const Size size = scaler.Scale(frame.texture.get(), frame.client,
                                 region_->Pixels(bridge::Side::kPeer, slot));
  Send(slot, size, answered);
}

void Publisher::KeepAlive(Scaler& scaler) {
  const bool is_due =
      sent_ticks_ != 0 && Now() - sent_ticks_ >= keep_alive_ticks_;
  if (!is_due) {
    return;
  }

  const std::uint32_t slot =
      bridge::BeginPicture(region_->ChannelOf(bridge::Side::kPeer));
  scaler.Read(region_->Pixels(bridge::Side::kPeer, slot));
  Send(slot, size_, PoseAt(Now() - delay_ticks_));
}

void Publisher::Send(std::uint32_t slot, Size size, std::uint64_t answered) {
  bridge::Channel& channel = region_->ChannelOf(bridge::Side::kPeer);
  size_ = size;
  sent_ticks_ = Now();
  channel.pictures[slot] = {.frame_id = ++frame_id_,
                            .answered_frame_id = answered,
                            .timestamp_ticks = sent_ticks_,
                            .width = size.width,
                            .height = size.height,
                            .pitch = size.width * bridge::kBytesPerPixel,
                            .reserved = 0};
  bridge::PublishPicture(channel, slot);
  region_->Signal(bridge::Side::kPeer);
}

}  // namespace capture
