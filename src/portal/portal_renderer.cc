#include "portal/portal_renderer.h"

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

// Marks the visible part of the doorway in the stencil buffer. It also writes
// depth, so effects drawn later stay hidden behind the doorway.
void MarkDoorway(IDirect3DDevice9* device, const Portal& portal) {
  const D3DMATRIX identity = {
      {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}}};
  device->SetTransform(D3DTS_WORLD, &identity);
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

// Copies the guest frame, pixel for pixel, onto the marked part.
void FillDoorway(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame) {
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
  device->SetTexture(0, guest_frame);
  device->SetRenderState(D3DRS_COLORWRITEENABLE, kAllColorChannels);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
  device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
  device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);
  device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
  device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
  device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
  device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
  device->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
  device->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
  device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
  device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
  device->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
  device->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, screen, sizeof(ScreenVertex));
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

Vector3 Cross(const Vector3& lhs, const Vector3& rhs) {
  return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z,
          lhs.x * rhs.y - lhs.y * rhs.x};
}

float Dot(const Vector3& lhs, const Vector3& rhs) {
  return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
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
                IDirect3DTexture9* guest_frame) {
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
    FillDoorway(device, guest_frame);
  });
}

void DrawFullScreen(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame) {
  KeepingState(device, [&] {
    device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
    FillDoorway(device, guest_frame);
  });
}

}  // namespace multiverse::portal
