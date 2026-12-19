// The host's camera pose as it arrives on the frame bridge, and whether the
// host is still publishing.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_POSE_FEED_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_POSE_FEED_H_

#include <windows.h>

#include <cstdint>
#include <optional>
#include <string>

#include "bridge/protocol.h"
#include "bridge/shared_region.h"

namespace multiverse::gta5 {

// A pose this old means the host stopped publishing.
inline constexpr ULONGLONG kStaleMilliseconds = 500;

class PoseFeed {
 public:
  // Creates the region, as the peer the host looks for.
  // False, with the reason in `error`, if the bridge cannot be opened.
  bool Open(std::string& error);

  // The latest pose while the host keeps publishing new ones. A pose left in
  // memory from before the first call does not count.
  std::optional<bridge::Pose> Poll(ULONGLONG now_ms);

  // The last pose written, however old.
  [[nodiscard]] std::optional<bridge::Pose> Latest() const;

  // The host's process, or 0 before it has joined.
  [[nodiscard]] DWORD HostProcess() const;

  // Tells the host which of its frames the camera shows (0 for none) and how
  // often the player has walked back.
  void Report(std::uint64_t shown_frame_id, std::uint32_t returns);

 private:
  bridge::SharedRegion region_;
  std::optional<std::uint64_t> last_ticks_;
  std::optional<ULONGLONG> changed_ms_;
  bool is_open_ = false;
};

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_POSE_FEED_H_
