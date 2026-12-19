#include "portal/portal_renderer.h"

#include <algorithm>
#include <array>
#include <cmath>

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

// The doorway is drawn as a grid, since its picture bends where the ground
// seen through it meets the far scenery.
constexpr int kColumns = 16;
constexpr int kRows = 32;
// How far off, in metres, whatever is not ground is taken to be.
constexpr float kSceneryDistance = 60.0f;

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

// The picture's texture coordinates for a point of the doorway, as the eye sees
// it now. Behind the point is taken to be the ground, at the level of the
// doorway's floor, or else scenery far away. So the ground keeps its place
// wherever the eye has moved since the picture was rendered.
class Lookup {
 public:
  Lookup(const View& view, const D3DSURFACE_DESC& size, const Vector3& eye,
         float floor)
      : view_(view),
        right_(Cross(view.forward, view.up)),
        moved_(Subtract(eye, view.position)),
        eye_(eye),
        floor_(floor),
        y_scale_(kHalf / view.tan_half_vertical_fov),
        x_scale_(y_scale_ * static_cast<float>(size.Height) /
                 static_cast<float>(size.Width)),
        // Direct3D 9 puts pixel centres half a pixel off the texel centres.
        u_middle_(kHalf + kHalf / static_cast<float>(size.Width)),
        v_middle_(kHalf + kHalf / static_cast<float>(size.Height)) {
  }

  [[nodiscard]] ProjectedVertex At(const Vector3& point) const {
    const Vector3 ray = Subtract(point, eye_);
    const float length = std::sqrt(Dot(ray, ray));
    // The point over the distance to what lies behind it: linear across the
    // doorway, so the picture does not warp between the grid's points.
    const float above = eye_.z - floor_;
    const bool is_over_floor = above > 0.0f;
    const float to_ground = is_over_floor ? (eye_.z - point.z) / above : 0.0f;
    const float nearness = std::max(to_ground, length / kSceneryDistance);
    const Vector3 seen = {ray.x + moved_.x * nearness,
                          ray.y + moved_.y * nearness,
                          ray.z + moved_.z * nearness};
    const float depth = Dot(seen, view_.forward);
    return {point, Dot(seen, right_) * x_scale_ + depth * u_middle_,
            -Dot(seen, view_.up) * y_scale_ + depth * v_middle_, depth};
  }

 private:
  View view_;
  Vector3 right_;
  Vector3 moved_;  // From the picture's camera to the eye.
  Vector3 eye_;
  float floor_;
  float y_scale_;
  float x_scale_;
  float u_middle_;
  float v_middle_;
};

Vector3 Between(const Vector3& from, const Vector3& to, float share) {
  return {from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share,
          from.z + (to.z - from.z) * share};
}

// One row of the grid as a triangle strip.
using Row = std::array<ProjectedVertex, 2 * (kColumns + 1)>;

Row RowOf(const Lookup& lookup, const std::array<Vector3, 4>& corners,
          int i_row) {
  Row row = {};
  for (std::size_t i = 0; i < row.size(); ++i) {
    // A strip takes the row's two edges in turn, column by column.
    const std::size_t column = i / 2;
    const float across = static_cast<float>(column) / kColumns;
    const float along =
        static_cast<float>(i_row + static_cast<int>(i % 2)) / kRows;
    row[i] = lookup.At(Between(Between(corners[0], corners[1], across),
                               Between(corners[2], corners[3], across), along));
  }
  return row;
}

// Paints the picture onto the marked doorway.
void ProjectOntoDoorway(IDirect3DDevice9* device, const Portal& portal,
                        const Picture& picture, const Vector3& eye) {
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  picture.frame->GetLevelDesc(0, &desc);
  const Lookup lookup(picture.view, desc, eye, portal.host.floor.z);
  const std::array<Vector3, 4> corners = Corners(portal);
  device->SetFVF(kProjectedFormat);
  device->SetTransform(D3DTS_TEXTURE0, &kIdentity);
  SampleFrame(device, picture.frame, D3DTEXF_LINEAR);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
  for (int i_row = 0; i_row < kRows; ++i_row) {
    const Row row = RowOf(lookup, corners, i_row);
    device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2 * kColumns, row.data(),
                            sizeof(ProjectedVertex));
  }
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
    ProjectOntoDoorway(device, portal, picture, eye);
  });
}

void DrawFullScreen(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame) {
  KeepingState(device, [&] {
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    FillScreen(device, guest_frame);
  });
}

}  // namespace multiverse::portal
