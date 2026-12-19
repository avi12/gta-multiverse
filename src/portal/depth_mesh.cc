// The surface is a grid over the depth image, drawn inside the doorway's
// stencil mark with a depth test of its own.

#include "portal/depth_mesh.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>

namespace multiverse::portal {
namespace {

constexpr wchar_t kDepthName[] = L"Local\\gta_multiverse_depth_v6";
constexpr int kDepthColumns = 480;
constexpr int kDepthRows = 270;
constexpr std::size_t kDepthCells =
    std::size_t{kDepthColumns} * std::size_t{kDepthRows};

// The shared block's start; the depth follows it.
struct Header {
  std::uint32_t sequence;
  std::uint32_t size;
  std::uint64_t frame_id;
};

// Cells of the grid; every other depth sample.
constexpr int kColumns = 240;
constexpr int kRows = 135;
constexpr int kVertices = (kColumns + 1) * (kRows + 1);
constexpr int kIndicesPerCell = 6;
// Further than this, in metres, is as good as the sky.
constexpr float kFarthest = 500.0f;
constexpr float kHalf = 0.5f;
constexpr DWORD kStencilMark = 1;

struct ScreenPoint {
  float x, y, z, rhw;
};

struct Vertex {
  core::Vector3 position;
  float u, v, w;
};
constexpr DWORD kFormat = D3DFVF_XYZ | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0);

core::Vector3 Along(const core::Vector3& from, const core::Vector3& axis,
                    float distance) {
  return {from.x + axis.x * distance, from.y + axis.y * distance,
          from.z + axis.z * distance};
}

// A place in the depth image, as shares of the way across and down, and the
// depth there.
struct Spot {
  float across;
  float down;
  float depth;
};

// Turns a place in the depth image into a place in the world, and that into
// where the picture shows it.
class Placing {
 public:
  Placing(const MeshCameras& cameras, float aspect)
      : cameras_(cameras),
        depth_right_(core::Cross(cameras.depth.forward, cameras.depth.up)),
        picture_right_(
            core::Cross(cameras.picture.forward, cameras.picture.up)),
        aspect_(aspect) {
  }

  [[nodiscard]] Vertex At(const Spot& spot) const {
    const auto& [across, down, depth] = spot;
    const bool is_sky = depth <= 0.0f;
    const float away =
        is_sky ? kFarthest : std::min(cameras_.near_clip / depth, kFarthest);
    const float tangent = cameras_.depth.tan_half_vertical_fov;
    const float side = (across * 2.0f - 1.0f) * tangent * aspect_;
    const float rise = (1.0f - down * 2.0f) * tangent;
    core::Vector3 world =
        Along(cameras_.depth.position, cameras_.depth.forward, away);
    world = Along(world, depth_right_, side * away);
    world = Along(world, cameras_.depth.up, rise * away);

    const core::View& picture = cameras_.picture;
    const core::Vector3 seen = core::Subtract(world, picture.position);
    const float ahead = core::Dot(seen, picture.forward);
    const float y_scale = kHalf / picture.tan_half_vertical_fov;
    const float picture_x = core::Dot(seen, picture_right_) * y_scale / aspect_;
    const float picture_y = -core::Dot(seen, picture.up) * y_scale;
    return {world, picture_x + ahead * kHalf, picture_y + ahead * kHalf, ahead};
  }

 private:
  MeshCameras cameras_;
  core::Vector3 depth_right_;
  core::Vector3 picture_right_;
  float aspect_;
};

std::vector<Vertex> Vertices(const DepthFrame& depth, const Placing& placing) {
  std::vector<Vertex> vertices;
  vertices.reserve(kVertices);
  for (int i_row = 0; i_row <= kRows; ++i_row) {
    const float down = static_cast<float>(i_row) / kRows;
    for (int i = 0; i <= kColumns; ++i) {
      const float across = static_cast<float>(i) / kColumns;
      vertices.push_back(placing.At({across, down, depth.At(across, down)}));
    }
  }
  return vertices;
}

// The two triangles of the cell whose first corner is vertex `here`.
void AddCell(int here, std::vector<std::uint16_t>& indices) {
  const int below = here + kColumns + 1;
  for (const int corner : {here, here + 1, below, here + 1, below + 1, below}) {
    indices.push_back(static_cast<std::uint16_t>(corner));
  }
}

std::vector<std::uint16_t> Triangles() {
  std::vector<std::uint16_t> indices;
  indices.reserve(std::size_t{kColumns} * kRows * kIndicesPerCell);
  for (int i_row = 0; i_row < kRows; ++i_row) {
    for (int i = 0; i < kColumns; ++i) {
      AddCell(i_row * (kColumns + 1) + i, indices);
    }
  }
  return indices;
}

// Sets the depth of the marked pixels, whatever it was, without colour.
void FillMarkedDepth(IDirect3DDevice9* device, float depth) {
  D3DVIEWPORT9 port = {};
  device->GetViewport(&port);
  const float right = static_cast<float>(port.X + port.Width);
  const float bottom = static_cast<float>(port.Y + port.Height);
  const float left = static_cast<float>(port.X);
  const float top = static_cast<float>(port.Y);
  const std::array<ScreenPoint, 4> screen = {{{left, top, depth, 1.0f},
                                              {right, top, depth, 1.0f},
                                              {left, bottom, depth, 1.0f},
                                              {right, bottom, depth, 1.0f}}};
  device->SetFVF(D3DFVF_XYZRHW);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, screen.data(),
                          sizeof(ScreenPoint));
}

void UseMarkedPlainState(IDirect3DDevice9* device, IDirect3DTexture9* picture) {
  device->SetVertexShader(nullptr);
  device->SetPixelShader(nullptr);
  for (const D3DRENDERSTATETYPE state :
       {D3DRS_LIGHTING, D3DRS_FOGENABLE, D3DRS_ALPHABLENDENABLE,
        D3DRS_ALPHATESTENABLE, D3DRS_SCISSORTESTENABLE}) {
    device->SetRenderState(state, FALSE);
  }
  device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
  device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
  device->SetRenderState(D3DRS_STENCILREF, kStencilMark);
  device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
  device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
  device->SetTexture(0, picture);
  device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
  device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
  device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
  device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
  device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

// Puts the doorway's own depth back, so effects drawn later stay behind it.
void SealDoorway(IDirect3DDevice9* device, const Portal& portal) {
  const std::array<core::Vector3, 4> corners = Corners(portal);
  device->SetFVF(D3DFVF_XYZ);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners.data(),
                          sizeof(core::Vector3));
}

}  // namespace

DepthFrame::~DepthFrame() {
  const bool is_mapped = block_ != nullptr;
  if (is_mapped) {
    UnmapViewOfFile(block_);
  }
  const bool is_open = mapping_ != nullptr;
  if (is_open) {
    CloseHandle(mapping_);
  }
}

bool DepthFrame::Map() {
  const bool is_mapped = block_ != nullptr;
  if (is_mapped) {
    return true;
  }
  const bool is_open = mapping_ != nullptr;
  mapping_ =
      is_open ? mapping_ : OpenFileMappingW(FILE_MAP_READ, FALSE, kDepthName);
  const bool is_absent = mapping_ == nullptr;
  if (is_absent) {
    return false;
  }
  block_ = MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0, 0);
  return block_ != nullptr;
}

void DepthFrame::Poll() {
  if (!Map()) {
    return;
  }
  Header header = {};
  std::memcpy(&header, block_, sizeof(header));
  const bool is_changed = header.sequence != sequence_;
  const bool is_settled = header.sequence % 2 == 0;
  const bool is_new = is_changed && is_settled;
  if (!is_new) {
    return;
  }
  std::atomic_thread_fence(std::memory_order_acquire);
  std::vector<float> depth(kDepthCells);
  std::memcpy(depth.data(), static_cast<const char*>(block_) + sizeof(Header),
              depth.size() * sizeof(float));
  std::atomic_thread_fence(std::memory_order_acquire);
  Header after = {};
  std::memcpy(&after, block_, sizeof(after));
  const bool is_whole = after.sequence == header.sequence;
  if (is_whole) {
    depth_ = std::move(depth);
    sequence_ = header.sequence;
    frame_id_ = header.frame_id;
  }
}

float DepthFrame::At(float across, float down) const {
  const bool is_empty = depth_.empty();
  if (is_empty) {
    return 0.0f;
  }
  const int column = std::clamp(static_cast<int>(across * kDepthColumns), 0,
                                kDepthColumns - 1);
  const int row =
      std::clamp(static_cast<int>(down * kDepthRows), 0, kDepthRows - 1);
  return depth_[static_cast<std::size_t>(row) * kDepthColumns +
                static_cast<std::size_t>(column)];
}

void DrawDepthMesh(IDirect3DDevice9* device, const Portal& portal,
                   const DepthFrame& depth, const MeshCameras& cameras,
                   IDirect3DTexture9* picture) {
  D3DSURFACE_DESC size = {.Type = D3DRTYPE_SURFACE};
  picture->GetLevelDesc(0, &size);
  IDirect3DStateBlock9* state = nullptr;
  if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &state))) {
    return;
  }
  const float aspect =
      static_cast<float>(size.Width) / static_cast<float>(size.Height);
  const std::vector<Vertex> vertices =
      Vertices(depth, Placing(cameras, aspect));
  static const std::vector<std::uint16_t> kTriangles = Triangles();
  const D3DMATRIX identity = {
      {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}};

  UseMarkedPlainState(device, picture);
  device->SetTransform(D3DTS_WORLD, &identity);
  device->SetTransform(D3DTS_TEXTURE0, &identity);
  FillMarkedDepth(device, 1.0f);
  device->SetFVF(kFormat);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED |
                                                     D3DCOLORWRITEENABLE_GREEN |
                                                     D3DCOLORWRITEENABLE_BLUE);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
  device->DrawIndexedPrimitiveUP(
      D3DPT_TRIANGLELIST, 0, kVertices, kColumns * kRows * 2, kTriangles.data(),
      D3DFMT_INDEX16, vertices.data(), sizeof(Vertex));
  SealDoorway(device, portal);
  state->Apply();
  state->Release();
}

}  // namespace multiverse::portal
