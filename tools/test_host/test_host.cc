// Copyright 2026 gta-multiverse authors.
//
// Off-screen test host for a gta-multiverse guest engine DLL. Creates a
// hidden window and D3D9 device, steps the guest into a render target, saves
// frames as BMP files, then shuts down and boots the guest a second time.
//
// Usage: test_host <guest.dll> <game dir> <output dir> [frames]

#include <d3d9.h>
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <string>

#include "core/files/bitmap.h"
#include "core/memory/memory.h"
#include "engine_api/engine_api.h"
#include "test_host/crash_report.h"

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 720;
constexpr int kOffscreen = -4000;
constexpr int kDefaultFrames = 9000;
constexpr int kSaveEvery = 500;
// After the intro: look through a portal from the player's eyes, then walk.
constexpr int kPortalFrames = 120;
constexpr int kWalkFrames = 120;
// Frames after the player is ready at which the device is reset under them.
constexpr int kResetAfter = kPortalFrames + (kWalkFrames / 2);
constexpr float kEyeHeight = 1.0f;
constexpr int kSecondRunFrames = 120;
constexpr float kStepSeconds = 1.0f / 30.0f;
constexpr float kCameraFov = 70.0f;

struct Guest {
  decltype(&::MultiverseEngineInit) init;
  decltype(&::MultiverseEngineStep) step;
  decltype(&::MultiverseEngineIsReady) is_ready;
  decltype(&::MultiverseEngineOnLostDevice) on_lost_device;
  decltype(&::MultiverseEngineOnResetDevice) on_reset_device;
  decltype(&::MultiverseEngineShutdown) shutdown;
};

LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wparam,
                                 LPARAM lparam) {
  return DefWindowProcA(window, message, wparam, lparam);
}

HWND CreateHiddenWindow() {
  WNDCLASSA window_class = {};
  window_class.lpfnWndProc = WindowProcedure;
  window_class.hInstance = GetModuleHandleA(nullptr);
  window_class.lpszClassName = "MultiverseTestHost";
  RegisterClassA(&window_class);
  HWND window = CreateWindowExA(
      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, window_class.lpszClassName,
      "test host", WS_POPUP, kOffscreen, kOffscreen, kWidth, kHeight, nullptr,
      nullptr, window_class.hInstance, nullptr);
  ShowWindow(window, SW_SHOWNOACTIVATE);
  return window;
}

D3DPRESENT_PARAMETERS PresentParameters(HWND window) {
  D3DPRESENT_PARAMETERS present = {.SwapEffect = D3DSWAPEFFECT_DISCARD};
  present.BackBufferWidth = kWidth;
  present.BackBufferHeight = kHeight;
  present.BackBufferFormat = D3DFMT_A8R8G8B8;
  present.BackBufferCount = 1;
  present.hDeviceWindow = window;
  present.Windowed = TRUE;
  present.EnableAutoDepthStencil = TRUE;
  present.AutoDepthStencilFormat = D3DFMT_D24S8;
  present.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
  return present;
}

IDirect3DDevice9* CreateDevice(IDirect3D9* d3d9, HWND window) {
  D3DPRESENT_PARAMETERS present = PresentParameters(window);
  IDirect3DDevice9* device = nullptr;
  const HRESULT result = d3d9->CreateDevice(
      D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
      D3DCREATE_HARDWARE_VERTEXPROCESSING, &present, &device);
  if (FAILED(result)) {
    std::printf("CreateDevice failed hr=%08lx\n", result);
  }
  return device;
}

// Writes a BMP of the render target's first level.
bool SaveTarget(IDirect3DDevice9* device, IDirect3DTexture9* target,
                const std::string& path) {
  IDirect3DSurface9* source = nullptr;
  target->GetSurfaceLevel(0, &source);
  const bool is_saved = multiverse::core::SaveSurface(path, device, source);
  if (source) {
    source->Release();
  }
  return is_saved;
}

// The host's own backbuffer and depth, captured before any guest runs. A
// guest leaves its target bound, so the host rebinds these after each call.
struct HostTargets {
  IDirect3DSurface9* color;
  IDirect3DSurface9* depth;
};

HostTargets& Targets() {
  static HostTargets targets;
  return targets;
}

void CaptureHostTargets(IDirect3DDevice9* device) {
  device->GetRenderTarget(0, &Targets().color);
  device->GetDepthStencilSurface(&Targets().depth);
}

void RestoreHostTargets(IDirect3DDevice9* device) {
  device->SetRenderTarget(0, Targets().color);
  device->SetDepthStencilSurface(Targets().depth);
}

void PumpMessages() {
  MSG message;
  while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
    DispatchMessageA(&message);
  }
}

// The host's own frame, so the guest has to cope with foreign device state.
void DrawHostFrame(IDirect3DDevice9* device) {
  device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER,
                D3DCOLOR_XRGB(40, 0, 60), 1.0f, 0);
  device->BeginScene();
  device->SetRenderState(D3DRS_CULLMODE, D3DCULL_CW);
  device->SetRenderState(D3DRS_ZENABLE, FALSE);
  device->EndScene();
  device->Present(nullptr, nullptr, nullptr, nullptr);
}

// Puts the guest camera at the player's eyes, looking where they face.
void LookFromPlayer(const multiverse::PlayerState& player, bool is_enabled,
                    multiverse::CameraOverride* camera) {
  camera->enabled = is_enabled ? 1 : 0;
  camera->position[0] = player.position[0];
  camera->position[1] = player.position[1];
  camera->position[2] = player.position[2] + kEyeHeight;
  camera->forward[0] = -std::sin(player.heading);
  camera->forward[1] = std::cos(player.heading);
  camera->forward[2] = 0.0f;
  camera->up[0] = 0.0f;
  camera->up[1] = 0.0f;
  camera->up[2] = 1.0f;
  camera->fov_degrees = kCameraFov;
}

// The surfaces a guest draws into.
bool CreateGuestTargets(IDirect3DDevice9* device,
                        multiverse::InitParams& init) {
  return SUCCEEDED(device->CreateTexture(
             kWidth, kHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
             D3DPOOL_DEFAULT, &init.target, nullptr)) &&
         SUCCEEDED(device->CreateDepthStencilSurface(
             kWidth, kHeight, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE,
             &init.depth, nullptr));
}

// What every guest run shares.
struct Run {
  const Guest& guest;
  IDirect3DDevice9* device;
  multiverse::InitParams& init;
};

// Resets the device under a running guest, as a game does after losing it. It
// only succeeds if the guest let go of everything it must.
bool ResetDevice(const Run& run) {
  run.guest.on_lost_device();
  run.init.target->Release();
  run.init.depth->Release();
  Targets().color->Release();
  Targets().depth->Release();
  D3DPRESENT_PARAMETERS present = PresentParameters(run.init.window);
  const HRESULT reset = run.device->Reset(&present);
  if (FAILED(reset)) {
    std::printf("device reset failed hr=%08lx\n", reset);
    return false;
  }
  CaptureHostTargets(run.device);
  if (!CreateGuestTargets(run.device, run.init)) {
    return false;
  }
  run.guest.on_reset_device(run.init.target, run.init.depth, kWidth, kHeight);
  RestoreHostTargets(run.device);
  std::printf("device reset ok\n");
  return true;
}

void PrintReady(int frame, const multiverse::PlayerState& player) {
  std::printf("ready frame=%d at %.2f %.2f %.2f heading %.3f\n", frame,
              player.position[0], player.position[1], player.position[2],
              player.heading);
}

bool ResetWhenDue(const Run& run, int since_ready) {
  return since_ready != kResetAfter || ResetDevice(run);
}

bool StepGuest(const Run& run, const multiverse::InputFrame& input,
               const multiverse::CameraOverride& camera) {
  multiverse::StepParams step = {};
  step.dt_seconds = kStepSeconds;
  step.target = run.init.target;
  step.depth = run.init.depth;
  step.input = &input;
  step.camera = &camera;
  step.audio_gain = 0.0f;
  const bool has_stepped = run.guest.step(&step);
  RestoreHostTargets(run.device);
  return has_stepped;
}

void PrintWalk(const Guest& guest) {
  multiverse::PlayerState end = {};
  guest.is_ready(&end);
  std::printf("walked to %.2f %.2f %.2f\n", end.position[0], end.position[1],
              end.position[2]);
}

bool RunGuest(const Run& run, int frames, const std::string& prefix) {
  const bool is_started = run.guest.init(&run.init);
  RestoreHostTargets(run.device);
  if (!is_started) {
    std::printf("init failed\n");
    return false;
  }
  std::printf("init ok\n");
  multiverse::InputFrame input = {};
  multiverse::CameraOverride camera = {};
  multiverse::PlayerState player = {};
  int ready_frame = 0;
  for (int i_frame = 1; i_frame <= frames; ++i_frame) {
    PumpMessages();
    const bool is_newly_ready = ready_frame == 0 && run.guest.is_ready(&player);
    if (is_newly_ready) {
      ready_frame = i_frame;
      PrintReady(i_frame, player);
    }
    const int since_ready = ready_frame == 0 ? -1 : i_frame - ready_frame;
    const bool is_portal_view = since_ready >= 0 && since_ready < kPortalFrames;
    const bool is_walking = since_ready >= kPortalFrames;
    const bool is_walk_over = since_ready > kPortalFrames + kWalkFrames;
    if (is_walk_over) {
      break;
    }
    if (!ResetWhenDue(run, since_ready)) {
      return false;
    }
    LookFromPlayer(player, is_portal_view, &camera);
    input.has_focus = 1;
    input.key_down['W'] = is_walking ? 1 : 0;
    if (!StepGuest(run, input, camera)) {
      std::printf("step %d failed\n", i_frame);
      return false;
    }
    DrawHostFrame(run.device);
    const bool is_checkpoint = since_ready == kPortalFrames - 1 ||
                               since_ready == kPortalFrames + kWalkFrames;
    const bool is_save_due =
        is_checkpoint || (ready_frame == 0 && i_frame % kSaveEvery == 0);
    if (is_save_due) {
      const std::string path = prefix + std::to_string(i_frame) + ".bmp";
      std::printf("frame %d saved=%d\n", i_frame,
                  SaveTarget(run.device, run.init.target, path) ? 1 : 0);
    }
  }
  const bool has_been_ready = ready_frame != 0;
  if (has_been_ready) {
    PrintWalk(run.guest);
  }
  run.guest.shutdown();
  std::printf("shutdown ok\n");
  return true;
}

bool LoadGuest(const char* path, Guest& guest) {
  HMODULE module = LoadLibraryExA(path, nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  if (!module) {
    std::printf("cannot load %s (%lu)\n", path, GetLastError());
    return false;
  }
  using multiverse::core::FindExport;
  const bool is_missing_exports =
      !FindExport(module, "MultiverseEngineInit", guest.init) ||
      !FindExport(module, "MultiverseEngineStep", guest.step) ||
      !FindExport(module, "MultiverseEngineIsReady", guest.is_ready) ||
      !FindExport(module, "MultiverseEngineOnLostDevice",
                  guest.on_lost_device) ||
      !FindExport(module, "MultiverseEngineOnResetDevice",
                  guest.on_reset_device) ||
      !FindExport(module, "MultiverseEngineShutdown", guest.shutdown);
  if (is_missing_exports) {
    std::printf("missing exports\n");
    return false;
  }
  return true;
}

int Main(int argc, char** argv) {
  const bool is_usage_error = argc < 4;
  if (is_usage_error) {
    std::printf("usage: test_host <guest.dll> <game dir> <out dir> [frames]\n");
    return 2;
  }
  SetUnhandledExceptionFilter(multiverse::test_host::ReportCrash);
  setvbuf(stdout, nullptr, _IONBF, 0);
  const int frames = argc > 4
                         ? static_cast<int>(std::strtol(argv[4], nullptr, 10))
                         : kDefaultFrames;
  const std::string output_directory = argv[3];
  Guest guest = {};
  if (!LoadGuest(argv[1], guest)) {
    return 1;
  }
  HWND window = CreateHiddenWindow();
  IDirect3D9* d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
  IDirect3DDevice9* device = d3d9 ? CreateDevice(d3d9, window) : nullptr;
  if (!device) {
    std::printf("no device\n");
    return 1;
  }
  CaptureHostTargets(device);
  const std::string log_path = output_directory + "\\guest.log";
  multiverse::InitParams init = {};
  init.api_version = multiverse::kEngineApiVersion;
  init.window = window;
  init.device = device;
  init.game_directory = argv[2];
  init.log_path = log_path.c_str();
  init.width = kWidth;
  init.height = kHeight;
  init.streaming_budget_mb = 64;
  if (!CreateGuestTargets(device, init)) {
    std::printf("no guest targets\n");
    return 1;
  }

  const Run run = {guest, device, init};
  const bool is_first_passed =
      RunGuest(run, frames, output_directory + "\\run1-");
  const bool is_second_passed =
      is_first_passed &&
      RunGuest(run, kSecondRunFrames, output_directory + "\\run2-");
  init.target->Release();
  init.depth->Release();
  Targets().color->Release();
  Targets().depth->Release();
  device->Release();
  d3d9->Release();
  DestroyWindow(window);
  std::printf("result first=%d second=%d\n", is_first_passed ? 1 : 0,
              is_second_passed ? 1 : 0);
  // A normal exit leaves the process stuck in teardown, holding the exe open;
  // nothing is left to save, so end it directly.
  std::fflush(nullptr);
  TerminateProcess(GetCurrentProcess(),
                   is_first_passed && is_second_passed ? 0 : 1);
  return 1;
}

}  // namespace

int main(int argc, char** argv) {
  try {
    return Main(argc, argv);
  } catch (const std::exception& error) {
    std::fputs(error.what(), stderr);
    return 1;
  }
}
