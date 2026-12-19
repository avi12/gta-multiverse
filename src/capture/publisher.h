// Publishes scaled pictures as the bridge peer's, each answering the host pose
// the game's camera showed when it was rendered, as the game's plugin reports
// it in the peer pose.
#ifndef CAPTURE_PUBLISHER_H_
#define CAPTURE_PUBLISHER_H_

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>

#include "bridge/shared_region.h"
#include "capture/scaler.h"
#include "capture/window_capture.h"

namespace capture {

class Publisher {
 public:
  // A picture is taken to show what was reported `pose_delay_ms` before its
  // capture: the game's render latency.
  Publisher(const bridge::SharedRegion& region, DWORD pose_delay_ms);

  // Records the reported frame; call it more often than the game renders.
  void SamplePose();

  void Publish(Scaler& scaler, const Frame& frame);

  // Publishes the last picture again if none went out for a while, so an
  // unchanged window is not taken for a dead peer.
  void KeepAlive(Scaler& scaler);

 private:
  // A reported host frame (0 for none) and the time it was first seen.
  struct Sample {
    std::uint64_t frame_id = 0;
    std::uint64_t seen_ticks = 0;
  };
  static constexpr std::size_t kSamples = 256;

  [[nodiscard]] std::uint64_t PoseAt(std::uint64_t ticks) const;
  void Send(std::uint32_t slot, Size size, std::uint64_t answered);

  const bridge::SharedRegion* region_;
  std::uint64_t delay_ticks_ = 0;
  std::uint64_t keep_alive_ticks_ = 0;
  std::array<Sample, kSamples> samples_{};
  std::size_t newest_ = 0;
  std::uint64_t frame_id_ = 0;
  std::uint64_t sent_ticks_ = 0;
  Size size_;
};

}  // namespace capture

#endif  // CAPTURE_PUBLISHER_H_
