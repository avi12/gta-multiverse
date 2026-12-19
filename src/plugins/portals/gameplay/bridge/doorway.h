// The doorway showing the frame bridge peer's world (GTA V). While a peer is
// publishing, sends it the player's camera and draws its latest picture.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_DOORWAY_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_DOORWAY_H_

#include <d3d9.h>
#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "bridge/channel.h"
#include "bridge/d3d9_transfer.h"
#include "bridge/scenery/scenery.h"
#include "bridge/shared_region.h"
#include "portal/portal_math.h"

namespace multiverse::portals {

class BridgeDoorway {
 public:
  // Looks for a peer, at most once a second; true while one is connected.
  bool Connect();

  // Each frame the player is in San Andreas and a peer is connected: publishes
  // their camera and takes the peer's newest picture.
  void Update(IDirect3DDevice9* device, const portal::Anchor& door,
              const core::View& view, const core::Vector3& player,
              float heading);

  // True when the player's move from `from` to `to` walks through the doorway
  // while it shows a picture. The next Update tells the peer.
  bool Enter(const core::Vector3& from, const core::Vector3& to);

  // True once when the peer says the player walked back.
  bool HasComeBack();

  // Draws nothing until the next Update.
  void Hide() {
    is_shown_ = false;
  }

  // Inside the scene, after the world.
  void Draw(IDirect3DDevice9* device, const core::Vector3& eye) const;

  // Frees what a device reset cannot outlive.
  void ReleaseDevice();

 private:
  // A camera sent to the peer, kept until its picture comes back.
  struct Request {
    std::uint64_t frame_id = 0;
    core::View view = {};
  };
  static constexpr std::size_t kRequestCount = 64;

  // How the picture is shown; F9 steps through them, to tell apart a fault in
  // the peer's pictures from one in drawing them.
  enum class Mode {
    kLive,
    kStill,
    kFlat,
    kCount
  };

  void CycleModeOnHotkey();
  void SendPose(const core::View& view, const core::Vector3& player,
                float heading);
  void TakePicture(IDirect3DDevice9* device);
  void TakeScenery();
  bool Upload(IDirect3DDevice9* device, std::uint32_t slot);

  std::unique_ptr<bridge::SharedRegion> region_;
  std::unique_ptr<bridge::D3d9Transfer> transfer_;
  std::uint32_t width_ = 0;
  std::uint32_t height_ = 0;
  std::array<Request, kRequestCount> requests_ = {};
  std::uint64_t frame_id_ = 0;
  std::uint64_t picture_id_ = 0;    // The peer's, last uploaded.
  std::uint64_t picture_time_ = 0;  // GetTickCount64 of that upload.
  std::uint64_t last_probe_ = 0;    // GetTickCount64.
  std::uint32_t crossings_ = 0;     // Walks into the peer's world.
  bridge::CrossingWatch returns_{0};
  bool is_away_ = false;
  core::View picture_view_ = {};  // The camera it was rendered from.
  core::View view_ = {};          // The player's, this frame.
  portal::Anchor door_ = {};
  bridge::SceneryMapping scenery_mapping_;
  std::vector<core::Vector3> scenery_;  // In San Andreas.
  std::uint32_t scans_ = 0;             // The newest taken.
  core::Vector3 scenery_floor_ = {};    // Where it was placed.
  bool is_shown_ = false;
  bool has_logged_failure_ = false;
  bool is_mode_key_held_ = false;
  Mode mode_ = Mode::kLive;
};

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_DOORWAY_H_
