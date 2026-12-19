#include "portal/portal_renderer.h"

#include <algorithm>
#include <array>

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

// How far beyond the doorway, in metres, the picture's scenery is taken to
// stand: about the depth of a street. Right for any eye while the picture was
// drawn from it; otherwise what stands near this depth holds still.
constexpr float kSceneDepth = 25.0f;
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

// Paints the picture onto the marked doorway, each point of it taken from where
// the picture's camera saw that point.
void ProjectOntoDoorway(IDirect3DDevice9* device, const Portal& portal,
                        const Picture& picture, const Vector3& eye) {
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  picture.frame->GetLevelDesc(0, &desc);
  const float width = static_cast<float>(desc.Width);
  const float height = static_cast<float>(desc.Height);
  const View& view = picture.view;
  const Vector3 right = Cross(view.forward, view.up);
  const float y_scale = kHalf / view.tan_half_vertical_fov;
  const float x_scale = y_scale * height / width;
  const std::array<Vector3, 4> corners = Corners(portal);
  std::array<ProjectedVertex, 4> strip = {};
  // Each corner is looked up where the eye's ray through it meets the scenery.
  const float to_door = std::max(
      Dot(Subtract(portal.host.floor, eye), Facing(portal.host.heading)),
      kMinimumEyeDistance);
  const float reach = (to_door + kSceneDepth) / to_door;
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const Vector3 ray = Subtract(corners[i], eye);
    const Vector3 seen = {eye.x + ray.x * reach, eye.y + ray.y * reach,
                          eye.z + ray.z * reach};
    const Vector3 offset = Subtract(seen, view.position);
    const float depth = Dot(offset, view.forward);
    // Direct3D 9 puts pixel centres half a pixel off the texel centres.
    strip[i] = {
        corners[i],
        Dot(offset, right) * x_scale + depth * (kHalf + kHalf / width),
        -Dot(offset, view.up) * y_scale + depth * (kHalf + kHalf / height),
        depth};
  }
  device->SetFVF(kProjectedFormat);
  device->SetTransform(D3DTS_TEXTURE0, &kIdentity);
  SampleFrame(device, picture.frame, D3DTEXF_LINEAR);
  device->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS,
                               D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, strip.data(),
                          sizeof(ProjectedVertex));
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
