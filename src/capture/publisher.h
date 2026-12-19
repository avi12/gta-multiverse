// Publishes scaled pictures as the bridge peer's, each answering the host pose
// its frame stamp names (bridge/stamp/frame_stamp.h).
#ifndef CAPTURE_PUBLISHER_H_
#define CAPTURE_PUBLISHER_H_

#include <cstddef>
#include <cstdint>

#include "bridge/shared_region.h"
#include "capture/scaler.h"
#include "capture/window_capture.h"

namespace capture {

class Publisher {
 public:
  explicit Publisher(const bridge::SharedRegion& region);

  void Publish(Scaler& scaler, const Frame& frame);

  // Publishes the last picture again if none went out for a while, so an
  // unchanged window is not taken for a dead peer.
  void KeepAlive(Scaler& scaler);

 private:
  // Sends the picture just written to `slot`.
  void Send(std::uint32_t slot, Size size);

  const bridge::SharedRegion* region_;
  std::uint64_t keep_alive_ticks_ = 0;
  std::uint64_t frame_id_ = 0;
  std::uint64_t sent_ticks_ = 0;
  Size size_;
};

}  // namespace capture

#endif  // CAPTURE_PUBLISHER_H_
