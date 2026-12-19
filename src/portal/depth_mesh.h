// GTA V's picture as a surface: each point of its depth image placed in San
// Andreas and seen from wherever the eye is now.
#ifndef GTA_MULTIVERSE_SRC_PORTAL_DEPTH_MESH_H_
#define GTA_MULTIVERSE_SRC_PORTAL_DEPTH_MESH_H_

#include <d3d9.h>
#include <windows.h>

#include <cstdint>
#include <vector>

#include "bridge/depth_block.h"
#include "portal/portal_math.h"

namespace multiverse::portal {

// One grid of depth, as `bridge::DepthBlock` shares it.
class DepthFrame {
 public:
  ~DepthFrame();
  DepthFrame() = default;
  DepthFrame(const DepthFrame&) = delete;
  DepthFrame& operator=(const DepthFrame&) = delete;
  DepthFrame(DepthFrame&&) = delete;
  DepthFrame& operator=(DepthFrame&&) = delete;

  // Takes the newest frame, if there is one and it is whole.
  void Poll();

  // The host frame whose camera drew it, 0 before the first.
  [[nodiscard]] std::uint64_t FrameId() const {
    return frame_id_;
  }

  // Metres ahead at a share of the way across and down, 0 for the sky.
  [[nodiscard]] float At(float across, float down) const;

 private:
  // One over the metres of a ray, 0 for the sky.
  [[nodiscard]] float Nearness(int column, int row) const;

  // Maps the shared block once the game has made it.
  bool Map();

  const bridge::DepthBlock* block_ = nullptr;
  HANDLE mapping_ = nullptr;
  std::vector<float> nearness_;
  std::uint32_t sequence_ = 0;
  std::uint64_t frame_id_ = 0;
};

// The two cameras of a mesh: the one its depth was drawn from and the one its
// picture was, which may be frames apart.
struct MeshCameras {
  core::View depth;
  core::View picture;
};

// Paints over the doorway `DrawPortal` has just marked, hiding parts of
// the surface behind other parts as the eye sees them. Call with the scene's
// view and projection set. Leaves the device state as it found it.
void DrawDepthMesh(IDirect3DDevice9* device, const Portal& portal,
                   const DepthFrame& depth, const MeshCameras& cameras,
                   IDirect3DTexture9* picture);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_DEPTH_MESH_H_
