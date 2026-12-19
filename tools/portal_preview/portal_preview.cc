// Off-screen stand-in for the San Andreas host: draws a plain scene, puts a
// real guest engine behind a doorway in it, and saves views as BMP files.
//
// Usage: portal_preview <output dir> (<guest.dll> <game dir>)+

#include <d3d9.h>
#include <windows.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/bitmap.h"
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
// Where the hidden window sits, left of and above the screen.
constexpr int kOffscreen = -4000;
constexpr float kGroundHalfSize = 30.0f;
// Half the gap between the two pillars that frame the doorway.
constexpr float kPillarSpread = 2.0f;
// Where the pillar that hides part of the doorway stands.
constexpr float kBlockerX = 0.8f;
constexpr float kBlockerY = -2.0f;
constexpr float kDoorwaySpacing = 3.6f;
constexpr float kPlacementStep = 3.0f;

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

constexpr Shot kShots[] = {
    {"far", {0, -10, kEyeHeight}, {0, 0, kEyeHeight}},
    {"near", {0, -3.5f, kEyeHeight}, {0, 0, kEyeHeight}},
    {"left", {-5, -5, kEyeHeight + 1}, {0, 0, kEyeHeight}},
    {"above", {3, -6, 6}, {0, 0, 1}},
};

Vector3 Normalize(const Vector3& vector) {
  const float length = std::sqrt(vector.x * vector.x + vector.y * vector.y +
                                 vector.z * vector.z);
  return {vector.x / length, vector.y / length, vector.z / length};
}

Vector3 Cross(const Vector3& lhs, const Vector3& rhs) {
  return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z,
          lhs.x * rhs.y - lhs.y * rhs.x};
}

float Dot(const Vector3& lhs, const Vector3& rhs) {
  return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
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
  const Vector3 right = Cross(view.forward, view.up);
  const Vector3& upward = view.up;
  const Vector3& forward = view.forward;
  const Vector3& eye = view.position;
  const D3DMATRIX look = {
      {{right.x, upward.x, forward.x, 0, right.y, upward.y, forward.y, 0,
        right.z, upward.z, forward.z, 0, -Dot(right, eye), -Dot(upward, eye),
        -Dot(forward, eye), 1}}};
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

void Quad(IDirect3DDevice9* device, const std::array<Vector3, 4>& corners,
          D3DCOLOR color) {
  std::array<Vertex, 4> strip{};
  for (std::size_t i = 0; i < corners.size(); ++i) {
    strip[i] = {corners[i].x, corners[i].y, corners[i].z, color};
  }
  device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, strip.data(), sizeof(Vertex));
}

void Pillar(IDirect3DDevice9* device, float x, float y, D3DCOLOR color) {
  constexpr float kHalf = 0.3f;
  constexpr float kTall = 5.0f;
  Quad(device,
       {{{x - kHalf, y, 0},
         {x - kHalf, y, kTall},
         {x + kHalf, y, 0},
         {x + kHalf, y, kTall}}},
       color);
}

void DrawScene(IDirect3DDevice9* device) {
  device->SetRenderState(D3DRS_LIGHTING, FALSE);
  device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
  device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
  device->SetFVF(kVertexFormat);
  Quad(device,
       {{{-kGroundHalfSize, -kGroundHalfSize, 0},
         {-kGroundHalfSize, kGroundHalfSize, 0},
         {kGroundHalfSize, -kGroundHalfSize, 0},
         {kGroundHalfSize, kGroundHalfSize, 0}}},
       D3DCOLOR_XRGB(70, 110, 60));
  Pillar(device, -kPillarSpread, 0.0f, D3DCOLOR_XRGB(200, 180, 40));
  Pillar(device, kPillarSpread, 0.0f, D3DCOLOR_XRGB(200, 180, 40));
  // Stands in front of the doorway, so it must cover part of it.
  Pillar(device, kBlockerX, kBlockerY, D3DCOLOR_XRGB(200, 40, 40));
}

bool SaveBackBuffer(IDirect3DDevice9* device, const std::filesystem::path& to) {
  IDirect3DSurface9* back = nullptr;
  IDirect3DSurface9* copy = nullptr;
  D3DLOCKED_RECT lock = {};
  bool is_saved = false;
  device->GetRenderTarget(0, &back);
  device->CreateOffscreenPlainSurface(kWidth, kHeight, D3DFMT_X8R8G8B8,
                                      D3DPOOL_SYSTEMMEM, &copy, nullptr);
  const bool has_frame =
      back != nullptr && copy != nullptr &&
      SUCCEEDED(device->GetRenderTargetData(back, copy)) &&
      SUCCEEDED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY));
  if (has_frame) {
    is_saved = core::WriteBitmap(to, {lock.pBits, lock.Pitch, kWidth, kHeight});
    copy->UnlockRect();
  }
  if (copy) {
    copy->Release();
  }
  if (back) {
    back->Release();
  }
  return is_saved;
}

struct Guest {
  portal::GuestPaths paths;
  portal::GuestWorld world;
  portal::Portal door;
};

// Plays a guest through its intro and stands its doorway beside the others.
bool Open(Guest& guest, float across, HWND window, IDirect3DDevice9* device) {
  if (!guest.world.Start(guest.paths, window, device)) {
    return false;
  }
  multiverse::PlayerState player = {};
  const multiverse::CameraOverride idle = {};
  for (int i_frame = 0; i_frame < kMaxIntroFrames; ++i_frame) {
    const bool is_done =
        guest.world.IsReady(&player) || !guest.world.IsRunning();
    if (is_done) {
      break;
    }
    guest.world.Step(kStepSeconds, idle, 0.0f);
  }
  if (!guest.world.IsReady(&player)) {
    return false;
  }
  guest.door.host = {{across, 0, 0}, 0.0f};
  guest.door.guest =
      portal::DoorwayAhead(player, kDoorwayAhead, kPedCentreHeight);
  return true;
}

// Moves the guest's player and reports how far from the target they ended up.
float PlacementError(Guest& guest) {
  multiverse::PlayerState target = {};
  guest.world.IsReady(&target);
  const Vector3 forward = portal::Facing(target.heading);
  target.position[0] += forward.x * kPlacementStep;
  target.position[1] += forward.y * kPlacementStep;
  guest.world.PlacePlayer(target);
  for (int i = 0; i < kSettleFrames; ++i) {
    guest.world.Step(kStepSeconds, {}, 0.0f);
  }
  multiverse::PlayerState actual = {};
  guest.world.IsReady(&actual);
  return std::hypot(actual.position[0] - target.position[0],
                    actual.position[1] - target.position[1]);
}

// A hardware device that renders into the hidden window, or null.
IDirect3DDevice9* CreateDevice(HWND window) {
  IDirect3D9* d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
  if (!d3d9) {
    return nullptr;
  }
  D3DPRESENT_PARAMETERS present = {.SwapEffect = D3DSWAPEFFECT_DISCARD};
  present.BackBufferWidth = kWidth;
  present.BackBufferHeight = kHeight;
  present.BackBufferFormat = D3DFMT_X8R8G8B8;
  present.hDeviceWindow = window;
  present.Windowed = TRUE;
  present.EnableAutoDepthStencil = TRUE;
  present.AutoDepthStencilFormat = D3DFMT_D24S8;
  IDirect3DDevice9* device = nullptr;
  const HRESULT result = d3d9->CreateDevice(
      D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
      D3DCREATE_HARDWARE_VERTEXPROCESSING, &present, &device);
  return FAILED(result) ? nullptr : device;
}

// Runs a guest until it has settled on `camera`.
void Settle(Guest& guest, const multiverse::CameraOverride& camera) {
  for (int i = 0; i < kSettleFrames; ++i) {
    guest.world.Step(kStepSeconds, camera, 0.0f);
  }
}

// Draws the scene from each shot and saves it. Returns how many were saved.
int SaveShots(IDirect3DDevice9* device, const std::filesystem::path& out,
              const std::vector<std::unique_ptr<Guest>>& guests) {
  int saved = 0;
  for (const Shot& shot : kShots) {
    const portal::View view = ViewOf(shot);
    for (const auto& guest : guests) {
      Settle(*guest, portal::GuestCamera(guest->door, view));
    }
    device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
                  D3DCOLOR_XRGB(120, 160, 220), 1.0f, 0);
    device->BeginScene();
    SetCamera(device, view);
    DrawScene(device);
    for (const auto& guest : guests) {
      portal::DrawPortal(device, guest->door, guest->world.Target());
    }
    device->EndScene();
    saved +=
        SaveBackBuffer(device, out / (std::string(shot.name) + ".bmp")) ? 1 : 0;
  }
  return saved;
}

int Run(const std::filesystem::path& out,
        std::vector<std::unique_ptr<Guest>>& guests) {
  core::InitLog(out / "preview.log");
  HWND window =
      CreateWindowExA(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, "STATIC",
                      "portal preview", WS_POPUP, kOffscreen, kOffscreen,
                      kWidth, kHeight, nullptr, nullptr, nullptr, nullptr);
  ShowWindow(window, SW_SHOWNOACTIVATE);
  IDirect3DDevice9* device = CreateDevice(window);
  if (!device) {
    std::printf("no device\n");
    return 1;
  }

  float across = -kDoorwaySpacing * static_cast<float>(guests.size() - 1) / 2;
  for (const auto& guest : guests) {
    if (!Open(*guest, across, window, device)) {
      std::printf("guest %ls never became ready\n",
                  guest->paths.engine.filename().c_str());
      return 1;
    }
    across += kDoorwaySpacing;
  }
  const int saved = SaveShots(device, out, guests);
  for (const auto& guest : guests) {
    std::printf("result %ls placement_error=%.2f\n",
                guest->paths.engine.filename().c_str(), PlacementError(*guest));
    guest->world.Stop();
  }
  std::printf("result saved=%d\n", saved);
  return std::cmp_equal(saved, std::size(kShots)) ? 0 : 1;
}

}  // namespace
}  // namespace multiverse::preview

int wmain(int argc, wchar_t** argv) {
  const bool is_usage_error = argc < 4 || argc % 2 != 0;
  if (is_usage_error) {
    std::printf("usage: portal_preview <out dir> (<guest.dll> <game dir>)+\n");
    return 2;
  }
  std::vector<std::unique_ptr<multiverse::preview::Guest>> guests;
  for (int i = 2; i + 1 < argc; i += 2) {
    auto guest = std::make_unique<multiverse::preview::Guest>();
    guest->paths = {argv[i], argv[i + 1],
                    std::filesystem::path(argv[1]) /
                        ("guest" + std::to_string(i / 2) + ".log")};
    guests.push_back(std::move(guest));
  }
  const int result = multiverse::preview::Run(argv[1], guests);
  // Same as the test host: a normal exit hangs in teardown.
  std::fflush(nullptr);
  TerminateProcess(GetCurrentProcess(), result);
  return result;
}
