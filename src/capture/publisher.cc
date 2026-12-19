// The frame stamp and the triple-buffer publish.
#include "capture/publisher.h"

#include <windows.h>

#include <cstdint>
#include <optional>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "bridge/stamp/frame_stamp.h"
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

Publisher::Publisher(const bridge::SharedRegion& region)
    : region_(&region), keep_alive_ticks_(TicksOf(kKeepAliveMs)) {
}

void Publisher::Publish(Scaler& scaler, const Frame& frame) {
  const std::uint32_t slot =
      bridge::BeginPicture(region_->ChannelOf(bridge::Side::kPeer));
  const Size size = scaler.Scale(frame.texture.get(), frame.client,
                                 region_->Pixels(bridge::Side::kPeer, slot));
  Send(slot, size);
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
  Send(slot, size_);
}

void Publisher::Send(std::uint32_t slot, Size size) {
  std::byte* pixels = region_->Pixels(bridge::Side::kPeer, slot);
  const std::optional<std::uint16_t> stamp =
      bridge::ReadStamp(pixels, size.width, size.height);
  const std::optional<bridge::Pose> host =
      bridge::ReadPose(region_->ChannelOf(bridge::Side::kHost));
  const std::uint64_t answered =
      stamp && host ? bridge::StampedFrame(host->frame_id, *stamp) : 0;
  if (stamp) {
    bridge::HideStamp(pixels, size.width, size.height);
  }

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
