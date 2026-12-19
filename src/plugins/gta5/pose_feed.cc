// Reading the host channel and timing its silences.
#include "plugins/gta5/pose_feed.h"

#include <windows.h>

#include <optional>
#include <string>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/region_name.h"

namespace multiverse::gta5 {

bool PoseFeed::Open(std::string& error) {
  is_open_ = region_.Open(bridge::kRegionName, error);
  if (is_open_) {
    region_.ChannelOf(bridge::Side::kPeer)
        .writer_process_id.store(GetCurrentProcessId());
  }

  return is_open_;
}

std::optional<bridge::Pose> PoseFeed::Poll(ULONGLONG now_ms) {
  if (!is_open_) {
    return std::nullopt;
  }

  const std::optional<bridge::Pose> pose =
      bridge::ReadPose(region_.ChannelOf(bridge::Side::kHost));
  const bool is_new = pose && last_ticks_ != pose->timestamp_ticks;
  const bool is_unwritten = !pose && !last_ticks_;
  if (is_new) {
    const bool is_leftover = !last_ticks_.has_value();
    last_ticks_ = pose->timestamp_ticks;
    if (!is_leftover) {
      changed_ms_ = now_ms;
    }
  } else if (is_unwritten) {
    // An empty channel: whatever arrives next is fresh.
    last_ticks_ = 0;
  }

  const bool is_live =
      changed_ms_ && now_ms - *changed_ms_ < kStaleMilliseconds;
  return is_live ? pose : std::nullopt;
}

}  // namespace multiverse::gta5
