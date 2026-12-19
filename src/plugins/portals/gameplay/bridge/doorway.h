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
#include <optional>

#include "bridge/channel.h"
#include "bridge/d3d9_transfer.h"
#include "bridge/shared_region.h"
#include "portal/depth_mesh.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"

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

  // The peer's picture and the camera it is of, while it is publishing.
  [[nodiscard]] std::optional<portal::Picture> Shown() const;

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
  // Depth can lag its camera by some seconds.
  static constexpr std::size_t kRequestCount = 512;

  void SendPose(const core::View& view, const core::Vector3& player,
                float heading);
  void TakePicture(IDirect3DDevice9* device);
  void DrawDepth(IDirect3DDevice9* device, const portal::Portal& here) const;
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
  portal::DepthFrame depth_;
  portal::Anchor door_ = {};
  bool is_shown_ = false;
  bool has_logged_failure_ = false;
};

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_BRIDGE_DOORWAY_H_
