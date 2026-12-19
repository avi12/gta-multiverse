// Off-screen stand-in for the San Andreas host: draws a plain scene, puts a
// real guest engine behind a doorway in it, and saves views as BMP files.
//
// Usage: portal_preview <guest.dll> <game dir> <output dir>

#include <d3d9.h>
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>

#include "core/log.h"
#include "portal/guest_world.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"

namespace multiverse::preview {
namespace {

using portal::Vector3;

constexpr int kWidth = 1280;
constexpr int kHeight = 720;
constexpr float kStepSeconds = 1.0f / 30.0f;
constexpr int kMaxIntroFrames = 9000;
constexpr int kSettleFrames = 30;
constexpr float kPedCentreHeight = 1.0f;
// Keeps the guest's own player behind the doorway, out of the picture.
constexpr float kDoorwayAhead = 2.0f;
constexpr float kTanHalfFov = 0.5f;
constexpr float kEyeHeight = 1.7f;

struct Vertex {
  float x, y, z;
  D3DCOLOR color;
};
constexpr DWORD kVertexFormat = D3DFVF_XYZ | D3DFVF_DIFFUSE;

struct Shot {
  const char* name;
  Vector3 eye;
  Vector3 look_at;
};

Vector3 Normalize(const Vector3& v) {
  const float length = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
  return {v.x / length, v.y / length, v.z / length};
}

Vector3 Cross(const Vector3& a, const Vector3& b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

float Dot(const Vector3& a, const Vector3& b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

portal::View ViewOf(const Shot& shot) {
  portal::View view = {};
  view.position = shot.eye;
  view.forward =
      Normalize({shot.look_at.x - shot.eye.x, shot.look_at.y - shot.eye.y,
                 shot.look_at.z - shot.eye.z});
  view.up = Cross(Cross(view.forward, {0, 0, 1}), view.forward);
  view.up = Normalize(view.up);
  view.tan_half_vertical_fov = kTanHalfFov;
  return view;
}

void SetCamera(IDirect3DDevice9* device, const portal::View& view) {
  const Vector3 r = Cross(view.forward, view.up);
  const Vector3& u = view.up;
  const Vector3& f = view.forward;
  const Vector3& p = view.position;
  const D3DMATRIX look = {{{r.x, u.x, f.x, 0, r.y, u.y, f.y, 0, r.z, u.z, f.z,
                            0, -Dot(r, p), -Dot(u, p), -Dot(f, p), 1}}};
  constexpr float kNear = 0.3f;
  constexpr float kFar = 500.0f;
  const float y_scale = 1.0f / view.tan_half_vertical_fov;
  const float x_scale = y_scale * kHeight / kWidth;
  const float depth = kFar / (kFar - kNear);
  const D3DMATRIX lens = {{{x_scale, 0, 0, 0, 0, y_scale, 0, 0, 0, 0, depth, 1,
                            0, 0, -kNear * depth, 0}}};
  device->SetTransform(D3DTS_VIEW, &look);
  device->SetTransform(D3DTS_PROJECTION, &lens);
}

void Quad(IDirect3DDevice9* device, const Vector3& a, const Vector3& b,
          const Vector3& c, const Vector3& d, D3DCOLOR color) {
  const Vertex strip[] = {{a.x, a.y, a.z, color},
                          {b.x, b.y, b.z, color},
                          {c.x, c.y, c.z, color},
                          {d.x, d.y, d.z, color}};
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, strip, sizeof(Vertex));
}

void Pillar(IDirect3DDevice9* device, float x, float y, D3DCOLOR color) {
  constexpr float kHalf = 0.3f;
  constexpr float kTall = 5.0f;
  Quad(device, {x - kHalf, y, 0}, {x - kHalf, y, kTall}, {x + kHalf, y, 0},
       {x + kHalf, y, kTall}, color);
}

void DrawScene(IDirect3DDevice9* device) {
  device->SetRenderState(D3DRS_LIGHTING, FALSE);
  device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetFVF(kVertexFormat);
  Quad(device, {-30, -30, 0}, {-30, 30, 0}, {30, -30, 0}, {30, 30, 0},
       D3DCOLOR_XRGB(70, 110, 60));
  Pillar(device, -2.0f, 0.0f, D3DCOLOR_XRGB(200, 180, 40));
  Pillar(device, 2.0f, 0.0f, D3DCOLOR_XRGB(200, 180, 40));
  // Stands in front of the doorway, so it must cover part of it.
  Pillar(device, 0.8f, -2.0f, D3DCOLOR_XRGB(200, 40, 40));
}

bool SaveBackBuffer(IDirect3DDevice9* device, const std::filesystem::path& to) {
  IDirect3DSurface9* back = nullptr;
  IDirect3DSurface9* copy = nullptr;
  D3DLOCKED_RECT lock = {};
  bool saved = false;
  device->GetRenderTarget(0, &back);
  device->CreateOffscreenPlainSurface(kWidth, kHeight, D3DFMT_X8R8G8B8,
                                      D3DPOOL_SYSTEMMEM, &copy, nullptr);
  if (back != nullptr && copy != nullptr &&
      SUCCEEDED(device->GetRenderTargetData(back, copy)) &&
      SUCCEEDED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY))) {
    BITMAPFILEHEADER file = {};
    BITMAPINFOHEADER info = {sizeof(info), kWidth, -kHeight, 1, 32};
    file.bfType = 0x4D42;  // "BM"
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + kWidth * kHeight * 4;
    if (FILE* out = _wfopen(to.c_str(), L"wb")) {
      fwrite(&file, sizeof(file), 1, out);
      fwrite(&info, sizeof(info), 1, out);
      const auto* row = static_cast<const unsigned char*>(lock.pBits);
      for (int y = 0; y < kHeight; ++y, row += lock.Pitch) {
        fwrite(row, 4, kWidth, out);
      }
      fclose(out);
      saved = true;
    }
    copy->UnlockRect();
  }
  if (copy != nullptr) {
    copy->Release();
  }
  if (back != nullptr) {
    back->Release();
  }
  return saved;
}

int Run(const std::filesystem::path& engine,
        const std::filesystem::path& game_dir,
        const std::filesystem::path& out) {
  core::InitLog(out / "preview.log");
  const HWND window = CreateWindowExA(
      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC", "portal preview", WS_POPUP,
      -4000, -4000, kWidth, kHeight, nullptr, nullptr, nullptr, nullptr);
  ShowWindow(window, SW_SHOWNOACTIVATE);
  IDirect3D9* d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
  D3DPRESENT_PARAMETERS present = {};
  present.BackBufferWidth = kWidth;
  present.BackBufferHeight = kHeight;
  present.BackBufferFormat = D3DFMT_X8R8G8B8;
  present.SwapEffect = D3DSWAPEFFECT_DISCARD;
  present.hDeviceWindow = window;
  present.Windowed = TRUE;
  present.EnableAutoDepthStencil = TRUE;
  present.AutoDepthStencilFormat = D3DFMT_D24S8;
  IDirect3DDevice9* device = nullptr;
  if (d3d9 == nullptr ||
      FAILED(d3d9->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
                                D3DCREATE_HARDWARE_VERTEXPROCESSING, &present,
                                &device))) {
    std::printf("no device\n");
    return 1;
  }

  portal::GuestWorld guest;
  if (!guest.Start({engine, game_dir, out / "guest.log"}, window, device)) {
    std::printf("guest failed to start\n");
    return 1;
  }
  multiverse::PlayerState player = {};
  multiverse::CameraOverride idle = {};
  int frame = 0;
  while (guest.running() && !guest.IsReady(&player)) {
    if (++frame > kMaxIntroFrames) {
      break;
    }
    guest.Step(kStepSeconds, idle, 0.0f);
  }
  if (!guest.IsReady(&player)) {
    std::printf("guest never became ready\n");
    return 1;
  }

  portal::Portal door;
  door.host = {{0, 0, 0}, 0.0f};
  door.guest = portal::DoorwayAhead(player, kDoorwayAhead, kPedCentreHeight);
  const Shot shots[] = {
      {"far", {0, -10, kEyeHeight}, {0, 0, kEyeHeight}},
      {"near", {0, -3.5f, kEyeHeight}, {0, 0, kEyeHeight}},
      {"left", {-5, -5, kEyeHeight + 1}, {0, 0, kEyeHeight}},
      {"above", {3, -6, 6}, {0, 0, 1}},
  };
  int saved = 0;
  for (const Shot& shot : shots) {
    const portal::View view = ViewOf(shot);
    const multiverse::CameraOverride camera = portal::GuestCamera(door, view);
    for (int i = 0; i < kSettleFrames; ++i) {
      guest.Step(kStepSeconds, camera, 0.0f);
    }
    device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
                  D3DCOLOR_XRGB(120, 160, 220), 1.0f, 0);
    device->BeginScene();
    SetCamera(device, view);
    DrawScene(device);
    portal::DrawPortal(device, door, guest.target());
    device->EndScene();
    saved += SaveBackBuffer(device, out / (std::string(shot.name) + ".bmp"));
  }
  guest.Stop();
  std::printf("result intro_frames=%d saved=%d\n", frame, saved);
  return saved == static_cast<int>(std::size(shots)) ? 0 : 1;
}

}  // namespace
}  // namespace multiverse::preview

int wmain(int argc, wchar_t** argv) {
  if (argc < 4) {
    std::printf("usage: portal_preview <guest.dll> <game dir> <out dir>\n");
    return 2;
  }
  const int result = multiverse::preview::Run(argv[1], argv[2], argv[3]);
  // Same as the test host: a normal exit hangs in teardown.
  std::fflush(nullptr);
  TerminateProcess(GetCurrentProcess(), result);
  return result;
}
