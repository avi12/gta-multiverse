#include "portal/portal_renderer.h"

#include <algorithm>
#include <array>
#include <vector>

namespace multiverse::portal {
namespace {

constexpr DWORD kStencilMark = 1;
constexpr DWORD kStencilAllBits = 0xFF;
constexpr DWORD kAllColorChannels =
    D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN |
    D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA;

struct ScreenVertex {
  float x, y, z, rhw;
  float u, v;
};
constexpr DWORD kScreenFormat = D3DFVF_XYZRHW | D3DFVF_TEX1;

// `u`, `v` and `w` are divided by `w` for each pixel.
struct ProjectedVertex {
  Vector3 position;
  float u, v, w;
};
constexpr DWORD kProjectedFormat =
    D3DFVF_XYZ | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0);

// Half the frame: its middle, and its half-width, in texture coordinates.
constexpr float kHalf = 0.5f;

// The picture's scenery is taken to be a street: level with the doorway's floor,
// and closed this far beyond the doorway, in metres. Right for any eye while the
// picture was drawn from it; otherwise what lies on those holds still.
constexpr float kSceneDepth = 25.0f;
// The doorway is drawn in this many pieces each way, so that each follows the
// floor or the far side as it should.
constexpr int kColumns = 16;
constexpr int kRows = 48;
// Scenery nearer the picture's camera than this, in metres, is not drawn.
constexpr float kNearestScenery = 0.5f;
// Closer to the doorway than this, the eye counts as this far from it.
constexpr float kMinimumEyeDistance = 0.5f;

const D3DMATRIX kIdentity = {
    {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}};

// Marks the visible part of the doorway in the stencil buffer. It also writes
// depth, so effects drawn later stay hidden behind the doorway.
void MarkDoorway(IDirect3DDevice9* device, const Portal& portal) {
  device->SetTransform(D3DTS_WORLD, &kIdentity);
  device->SetFVF(D3DFVF_XYZ);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
  device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
  device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
  const std::array<Vector3, 4> corners = Corners(portal);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners.data(),
                          sizeof(Vector3));
}

// Paints `frame` over the marked part of the screen, ignoring depth.
void SampleFrame(IDirect3DDevice9* device, IDirect3DTexture9* frame,
                 D3DTEXTUREFILTERTYPE filter) {
  device->SetTexture(0, frame);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, kAllColorChannels);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
  device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
  device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
  device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_DISABLE);
  device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  device->SetSamplerState(0, D3DSAMP_MINFILTER, filter);
  device->SetSamplerState(0, D3DSAMP_MAGFILTER, filter);
  device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
  device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
}

// Copies the guest frame, pixel for pixel, over the screen.
void FillScreen(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame) {
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  guest_frame->GetLevelDesc(0, &desc);
  // Direct3D 9 puts pixel centres half a pixel off the texel centres.
  const float right = static_cast<float>(desc.Width) - 0.5f;
  const float bottom = static_cast<float>(desc.Height) - 0.5f;
  const ScreenVertex screen[] = {{-0.5f, -0.5f, 0, 1, 0, 0},
                                 {right, -0.5f, 0, 1, 1, 0},
                                 {-0.5f, bottom, 0, 1, 0, 1},
                                 {right, bottom, 0, 1, 1, 1}};
  device->SetFVF(kScreenFormat);
  SampleFrame(device, guest_frame, D3DTEXF_POINT);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, screen, sizeof(ScreenVertex));
}

// Where each point of the doorway is found in a picture.
class Lookup {
 public:
  Lookup(const Portal& portal, const Picture& picture, const Vector3& eye)
      : view_(picture.view),
        eye_(eye),
        right_(Cross(picture.view.forward, picture.view.up)),
        floor_(portal.host.floor.z),
        y_scale_(kHalf / picture.view.tan_half_vertical_fov) {
    D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
    picture.frame->GetLevelDesc(0, &desc);
    const float width = static_cast<float>(desc.Width);
    const float height = static_cast<float>(desc.Height);
    x_scale_ = y_scale_ * height / width;
    // Direct3D 9 puts pixel centres half a pixel off the texel centres.
    middle_u_ = kHalf + kHalf / width;
    middle_v_ = kHalf + kHalf / height;
    const float to_door = std::max(
        Dot(Subtract(portal.host.floor, eye), Facing(portal.host.heading)),
        kMinimumEyeDistance);
    far_reach_ = (to_door + kSceneDepth) / to_door;
  }

  // Where the picture shows `point`, which is drawn there.
  [[nodiscard]] ProjectedVertex Of(const Vector3& point) const {
    const Vector3 offset = Subtract(point, view_.position);
    const float depth = Dot(offset, view_.forward);
    return {point, Dot(offset, right_) * x_scale_ + depth * middle_u_,
            -Dot(offset, view_.up) * y_scale_ + depth * middle_v_, depth};
  }

  // Looked up where the eye's ray through `point` meets the scenery.
  [[nodiscard]] ProjectedVertex At(const Vector3& point) const {
    const Vector3 ray = Subtract(point, eye_);
    // A ray going down ends on the floor, if that comes first.
    const bool is_downward = ray.z < 0.0f;
    const float floor_reach =
        is_downward ? (floor_ - eye_.z) / ray.z : far_reach_;
    const float reach = std::clamp(floor_reach, 1.0f, far_reach_);
    ProjectedVertex seen = Of(Add(eye_, Scale(ray, reach)));
    seen.position = point;
    return seen;
  }

 private:
  View view_;
  Vector3 eye_;
  Vector3 right_;
  float floor_;
  float y_scale_;
  float x_scale_ = 0.0f;
  float middle_u_ = 0.0f;
  float middle_v_ = 0.0f;
  float far_reach_ = 1.0f;
};

// Paints the picture onto the marked doorway, each point of it taken from where
// the picture's camera saw that point.
void ProjectOntoDoorway(IDirect3DDevice9* device, const Portal& portal,
                        const Picture& picture, const Vector3& eye) {
  const Lookup lookup(portal, picture, eye);
  const std::array<Vector3, 4> corners = Corners(portal);
  const Vector3 across = Subtract(corners[2], corners[0]);
  const Vector3 upward = Subtract(corners[1], corners[0]);
  device->SetFVF(kProjectedFormat);
  device->SetTransform(D3DTS_TEXTURE0, &kIdentity);
  SampleFrame(device, picture.frame, D3DTEXF_LINEAR);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
  std::array<ProjectedVertex, std::size_t{2} * (kColumns + 1)> strip = {};
  for (int i_row = 0; i_row < kRows; ++i_row) {
    const float low = static_cast<float>(i_row) / static_cast<float>(kRows);
    const float high =
        static_cast<float>(i_row + 1) / static_cast<float>(kRows);
    for (int i = 0; i <= kColumns; ++i) {
      const Vector3 base = Add(
          corners[0],
          Scale(across, static_cast<float>(i) / static_cast<float>(kColumns)));
      const auto first = static_cast<std::size_t>(i) * 2;
      strip[first] = lookup.At(Add(base, Scale(upward, low)));
      strip[first + 1] = lookup.At(Add(base, Scale(upward, high)));
    }
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, kColumns * 2, strip.data(),
                            sizeof(ProjectedVertex));
  }
}

// Writes depth over the marked part of the screen: the far plane's, so that the
// scenery can be depth tested among itself, or then the doorway's again.
void SetDoorwayDepth(IDirect3DDevice9* device, const Portal& portal,
                     float far_depth) {
  D3DVIEWPORT9 port = {};
  device->GetViewport(&port);
  device->SetTexture(0, nullptr);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_ALWAYS);
  const bool is_clearing = far_depth > 0.0f;
  if (is_clearing) {
    const float right = static_cast<float>(port.Width);
    const float bottom = static_cast<float>(port.Height);
    const ScreenVertex screen[] = {{0, 0, far_depth, 1, 0, 0},
                                   {right, 0, far_depth, 1, 0, 0},
                                   {0, bottom, far_depth, 1, 0, 0},
                                   {right, bottom, far_depth, 1, 0, 0}};
    device->SetFVF(kScreenFormat);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, screen,
                            sizeof(ScreenVertex));
    return;
  }
  const std::array<Vector3, 4> corners = Corners(portal);
  device->SetFVF(D3DFVF_XYZ);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corners.data(),
                          sizeof(Vector3));
}

// The triangles of the picture's scenery that lie beyond the doorway and in
// front of the picture's camera, each corner looked up in the picture.
std::vector<ProjectedVertex> SceneryTriangles(const Portal& portal,
                                              const Picture& picture) {
  const Lookup lookup(portal, picture, picture.view.position);
  const Vector3 into = Facing(portal.host.heading);
  const auto is_shown = [&](const Vector3& point) {
    const bool is_beyond = Dot(Subtract(point, portal.host.floor), into) > 0.0f;
    const float depth =
        Dot(Subtract(point, picture.view.position), picture.view.forward);
    const bool is_ahead = depth > kNearestScenery;
    return is_beyond && is_ahead;
  };
  const auto columns = static_cast<std::size_t>(picture.columns);
  std::vector<ProjectedVertex> triangles;
  const auto add = [&](const std::array<std::size_t, 3>& corners) {
    const bool is_whole = std::ranges::all_of(corners, [&](std::size_t index) {
      return is_shown(picture.scenery[index]);
    });
    if (!is_whole) {
      return;
    }
    for (const std::size_t index : corners) {
      triangles.push_back(lookup.Of(picture.scenery[index]));
    }
  };
  for (std::size_t i = 0; i + columns + 1 < picture.scenery.size(); ++i) {
    const bool is_row_end = i % columns == columns - 1;
    if (!is_row_end) {
      add({i, i + columns, i + 1});
      add({i + 1, i + columns, i + columns + 1});
    }
  }
  return triangles;
}

// Paints the picture onto the other world's own shape, seen through the marked
// doorway, so that it is right from wherever the eye now is.
void ProjectOntoScenery(IDirect3DDevice9* device, const Portal& portal,
                        const Picture& picture) {
  const std::vector<ProjectedVertex> triangles =
      SceneryTriangles(portal, picture);
  if (triangles.empty()) {
    return;
  }
  SetDoorwayDepth(device, portal, 1.0f);
  device->SetFVF(kProjectedFormat);
  device->SetTransform(D3DTS_TEXTURE0, &kIdentity);
  SampleFrame(device, picture.frame, D3DTEXF_LINEAR);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, TRUE);
  device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
  device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,
                          static_cast<UINT>(triangles.size() / 3),
                          triangles.data(), sizeof(ProjectedVertex));
  SetDoorwayDepth(device, portal, 0.0f);
}

// Fixed function, with nothing that would discard or alter the guest's pixels.
void UsePlainPipeline(IDirect3DDevice9* device) {
  device->SetVertexShader(nullptr);
  device->SetPixelShader(nullptr);
  device->SetRenderState(D3DRS_LIGHTING, FALSE);
  device->SetRenderState(D3DRS_FOGENABLE, FALSE);
  device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
  device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
  device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
}

// Runs `draw` and then puts every device state back.
template <typename Draw>
void KeepingState(IDirect3DDevice9* device, Draw draw) {
  IDirect3DStateBlock9* state = nullptr;
  if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &state))) {
    return;
  }
  UsePlainPipeline(device);
  draw();
  state->Apply();
  state->Release();
}

}  // namespace

void UseView(IDirect3DDevice9* device, const View& view, float aspect,
             float near_clip, float far_clip) {
  const Vector3 right = Cross(view.forward, view.up);
  const Vector3& upward = view.up;
  const Vector3& forward = view.forward;
  const Vector3& eye = view.position;
  const D3DMATRIX look = {
      {{right.x, upward.x, forward.x, 0, right.y, upward.y, forward.y, 0,
        right.z, upward.z, forward.z, 0, -Dot(right, eye), -Dot(upward, eye),
        -Dot(forward, eye), 1}}};
  const float y_scale = 1.0f / view.tan_half_vertical_fov;
  const float x_scale = y_scale / aspect;
  const float depth = far_clip / (far_clip - near_clip);
  const D3DMATRIX lens = {{{x_scale, 0, 0, 0, 0, y_scale, 0, 0, 0, 0, depth, 1,
                            0, 0, -near_clip * depth, 0}}};
  device->SetTransform(D3DTS_VIEW, &look);
  device->SetTransform(D3DTS_PROJECTION, &lens);
}

void DrawPortal(IDirect3DDevice9* device, const Portal& portal,
                const Picture& picture, const Vector3& eye) {
  KeepingState(device, [&] {
    device->Clear(0, nullptr, D3DCLEAR_STENCIL, 0, 1.0f, 0);
    device->SetTexture(0, nullptr);
    device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
    device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
    device->SetRenderState(D3DRS_STENCILREF, kStencilMark);
    device->SetRenderState(D3DRS_STENCILMASK, kStencilAllBits);
    device->SetRenderState(D3DRS_STENCILWRITEMASK, kStencilAllBits);
    device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
    device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
    MarkDoorway(device, portal);
    // The floor and wall first, to fill what the shape leaves open.
    ProjectOntoDoorway(device, portal, picture, eye);
    if (!picture.scenery.empty()) {
      ProjectOntoScenery(device, portal, picture);
    }
  });
}

void DrawFullScreen(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame) {
  KeepingState(device, [&] {
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    FillScreen(device, guest_frame);
  });
}

}  // namespace multiverse::portal
