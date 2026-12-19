// Copyright 2026 gta-multiverse authors.
//
// Off-screen test host for a gta-multiverse guest engine DLL. Creates a
// hidden window and D3D9 device, steps the guest into a render target, saves
// frames as BMP files, then shuts down and boots the guest a second time.
//
// Usage: test_host <guest.dll> <game dir> <output dir> [frames]

#include <d3d9.h>
#include <dbghelp.h>
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "engine_api/engine_api.h"

namespace {

constexpr int kMaxCrashFrames = 32;

void PrintAddress(HANDLE process, DWORD64 address) {
  alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME];
  auto* symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
  symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
  symbol->MaxNameLen = MAX_SYM_NAME;
  DWORD64 displacement = 0;
  IMAGEHLP_LINE64 line = {};
  line.SizeOfStruct = sizeof(line);
  DWORD line_displacement = 0;
  const bool named =
      SymFromAddr(process, address, &displacement, symbol) != FALSE;
  const bool has_line =
      SymGetLineFromAddr64(process, address, &line_displacement, &line) !=
      FALSE;
  std::printf("  %08llx %s+0x%llx %s:%lu\n", address,
              named ? symbol->Name : "?", displacement,
              has_line ? line.FileName : "", has_line ? line.LineNumber : 0);
}

// Prints the faulting address and stack, symbolized from the guest's PDB.
LONG WINAPI ReportCrash(EXCEPTION_POINTERS* info) {
  HANDLE process = GetCurrentProcess();
  SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
  SymInitialize(process, nullptr, TRUE);
  std::printf("crash code=%08lx\n", info->ExceptionRecord->ExceptionCode);
  CONTEXT context = *info->ContextRecord;
  STACKFRAME64 frame = {};
  frame.AddrPC.Offset = context.Eip;
  frame.AddrPC.Mode = AddrModeFlat;
  frame.AddrFrame.Offset = context.Ebp;
  frame.AddrFrame.Mode = AddrModeFlat;
  frame.AddrStack.Offset = context.Esp;
  frame.AddrStack.Mode = AddrModeFlat;
  for (int i = 0;
       i < kMaxCrashFrames &&
       StackWalk64(IMAGE_FILE_MACHINE_I386, process, GetCurrentThread(), &frame,
                   &context, nullptr, SymFunctionTableAccess64,
                   SymGetModuleBase64, nullptr);
       ++i) {
    PrintAddress(process, frame.AddrPC.Offset);
  }
  std::fflush(stdout);
  return EXCEPTION_EXECUTE_HANDLER;
}

constexpr int kWidth = 1280;
constexpr int kHeight = 720;
constexpr int kOffscreen = -4000;
constexpr int kDefaultFrames = 9000;
constexpr int kSaveEvery = 500;
// After the intro: look through a portal from the player's eyes, then walk.
constexpr int kPortalFrames = 120;
constexpr int kWalkFrames = 120;
constexpr float kEyeHeight = 1.0f;
constexpr int kSecondRunFrames = 120;
constexpr float kStepSeconds = 1.0f / 30.0f;
constexpr float kCameraFov = 70.0f;

using InitFn = bool (*)(const multiverse::InitParams*);
using StepFn = bool (*)(const multiverse::StepParams*);
using IsReadyFn = bool (*)(multiverse::PlayerState*);
using VoidFn = void (*)();

struct Guest {
  InitFn init;
  StepFn step;
  IsReadyFn is_ready;
  VoidFn shutdown;
};

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wparam,
                            LPARAM lparam) {
  return DefWindowProcA(window, message, wparam, lparam);
}

HWND CreateHiddenWindow() {
  WNDCLASSA window_class = {};
  window_class.lpfnWndProc = WindowProc;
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

IDirect3DDevice9* CreateDevice(IDirect3D9* d3d9, HWND window) {
  D3DPRESENT_PARAMETERS present = {};
  present.BackBufferWidth = kWidth;
  present.BackBufferHeight = kHeight;
  present.BackBufferFormat = D3DFMT_A8R8G8B8;
  present.BackBufferCount = 1;
  present.SwapEffect = D3DSWAPEFFECT_DISCARD;
  present.hDeviceWindow = window;
  present.Windowed = TRUE;
  present.EnableAutoDepthStencil = TRUE;
  present.AutoDepthStencilFormat = D3DFMT_D24S8;
  present.PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
  IDirect3DDevice9* device = nullptr;
  const HRESULT result = d3d9->CreateDevice(
      D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window,
      D3DCREATE_HARDWARE_VERTEXPROCESSING, &present, &device);
  if (FAILED(result)) {
    std::printf("CreateDevice failed hr=%08lx\n", result);
  }
  return device;
}

// Writes a 32-bit BMP of the render target's first level.
bool SaveTarget(IDirect3DDevice9* device, IDirect3DTexture9* target,
                const std::string& path) {
  IDirect3DSurface9* source = nullptr;
  IDirect3DSurface9* copy = nullptr;
  bool saved = false;
  target->GetSurfaceLevel(0, &source);
  device->CreateOffscreenPlainSurface(kWidth, kHeight, D3DFMT_A8R8G8B8,
                                      D3DPOOL_SYSTEMMEM, &copy, nullptr);
  D3DLOCKED_RECT locked;
  if (source != nullptr && copy != nullptr &&
      SUCCEEDED(device->GetRenderTargetData(source, copy)) &&
      SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY))) {
    BITMAPFILEHEADER file = {};
    BITMAPINFOHEADER info = {};
    info.biSize = sizeof(info);
    info.biWidth = kWidth;
    info.biHeight = -kHeight;  // Top-down rows.
    info.biPlanes = 1;
    info.biBitCount = 32;
    const DWORD bytes = kWidth * kHeight * 4;
    file.bfType = 0x4D42;  // "BM"
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + bytes;
    FILE* out = std::fopen(path.c_str(), "wb");
    if (out != nullptr) {
      std::fwrite(&file, sizeof(file), 1, out);
      std::fwrite(&info, sizeof(info), 1, out);
      const auto* row = static_cast<const unsigned char*>(locked.pBits);
      for (int y = 0; y < kHeight; ++y, row += locked.Pitch) {
        std::fwrite(row, 4, kWidth, out);
      }
      std::fclose(out);
      saved = true;
    }
    copy->UnlockRect();
  }
  if (copy != nullptr) {
    copy->Release();
  }
  if (source != nullptr) {
    source->Release();
  }
  return saved;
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
void LookFromPlayer(const multiverse::PlayerState& player, bool enabled,
                    multiverse::CameraOverride* camera) {
  camera->enabled = enabled ? 1 : 0;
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

bool RunGuest(const Guest& guest, IDirect3DDevice9* device, HWND window,
              const multiverse::InitParams& init, IDirect3DTexture9* target,
              IDirect3DSurface9* depth, int frames, const std::string& prefix) {
  const bool started = guest.init(&init);
  RestoreHostTargets(device);
  if (!started) {
    std::printf("init failed\n");
    return false;
  }
  std::printf("init ok\n");
  multiverse::InputFrame input = {};
  multiverse::CameraOverride camera = {};
  multiverse::PlayerState player = {};
  int ready_frame = 0;
  for (int frame = 1; frame <= frames; ++frame) {
    PumpMessages();
    if (ready_frame == 0 && guest.is_ready(&player)) {
      ready_frame = frame;
      std::printf("ready frame=%d at %.2f %.2f %.2f heading %.3f\n", frame,
                  player.position[0], player.position[1], player.position[2],
                  player.heading);
    }
    const int since_ready = ready_frame == 0 ? -1 : frame - ready_frame;
    const bool portal_view = since_ready >= 0 && since_ready < kPortalFrames;
    const bool walking = since_ready >= kPortalFrames;
    if (since_ready > kPortalFrames + kWalkFrames) {
      break;
    }
    LookFromPlayer(player, portal_view, &camera);
    input.has_focus = 1;
    input.key_down['W'] = walking ? 1 : 0;
    multiverse::StepParams step = {};
    step.dt_seconds = kStepSeconds;
    step.target = target;
    step.depth = depth;
    step.input = &input;
    step.camera = &camera;
    step.audio_gain = 0.0f;
    const bool stepped = guest.step(&step);
    RestoreHostTargets(device);
    if (!stepped) {
      std::printf("step %d failed\n", frame);
      return false;
    }
    DrawHostFrame(device);
    const bool checkpoint = since_ready == kPortalFrames - 1 ||
                            since_ready == kPortalFrames + kWalkFrames;
    if (checkpoint || (ready_frame == 0 && frame % kSaveEvery == 0)) {
      const std::string path = prefix + std::to_string(frame) + ".bmp";
      std::printf("frame %d saved=%d\n", frame,
                  SaveTarget(device, target, path) ? 1 : 0);
    }
  }
  if (ready_frame != 0) {
    multiverse::PlayerState end = {};
    guest.is_ready(&end);
    std::printf("walked to %.2f %.2f %.2f\n", end.position[0], end.position[1],
                end.position[2]);
  }
  guest.shutdown();
  std::printf("shutdown ok\n");
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 4) {
    std::printf("usage: test_host <guest.dll> <game dir> <out dir> [frames]\n");
    return 2;
  }
  SetUnhandledExceptionFilter(ReportCrash);
  setvbuf(stdout, nullptr, _IONBF, 0);
  const int frames = argc > 4 ? std::atoi(argv[4]) : kDefaultFrames;
  const std::string out_dir = argv[3];
  HMODULE module =
      LoadLibraryExA(argv[1], nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  if (module == nullptr) {
    std::printf("cannot load %s (%lu)\n", argv[1], GetLastError());
    return 1;
  }
  Guest guest;
  guest.init =
      reinterpret_cast<InitFn>(GetProcAddress(module, "MultiverseEngine_Init"));
  guest.step =
      reinterpret_cast<StepFn>(GetProcAddress(module, "MultiverseEngine_Step"));
  guest.is_ready = reinterpret_cast<IsReadyFn>(
      GetProcAddress(module, "MultiverseEngine_IsReady"));
  guest.shutdown = reinterpret_cast<VoidFn>(
      GetProcAddress(module, "MultiverseEngine_Shutdown"));
  if (!guest.init || !guest.step || !guest.is_ready || !guest.shutdown) {
    std::printf("missing exports\n");
    return 1;
  }
  HWND window = CreateHiddenWindow();
  IDirect3D9* d3d9 = Direct3DCreate9(D3D_SDK_VERSION);
  IDirect3DDevice9* device = d3d9 ? CreateDevice(d3d9, window) : nullptr;
  if (device == nullptr) {
    std::printf("no device\n");
    return 1;
  }
  CaptureHostTargets(device);
  IDirect3DTexture9* target = nullptr;
  IDirect3DSurface9* depth = nullptr;
  device->CreateTexture(kWidth, kHeight, 1, D3DUSAGE_RENDERTARGET,
                        D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &target, nullptr);
  device->CreateDepthStencilSurface(kWidth, kHeight, D3DFMT_D24S8,
                                    D3DMULTISAMPLE_NONE, 0, TRUE, &depth,
                                    nullptr);
  const std::string log_path = out_dir + "\\guest.log";
  multiverse::InitParams init = {};
  init.api_version = multiverse::kEngineApiVersion;
  init.window = window;
  init.device = device;
  init.game_dir = argv[2];
  init.log_path = log_path.c_str();
  init.target = target;
  init.depth = depth;
  init.width = kWidth;
  init.height = kHeight;
  init.streaming_budget_mb = 64;

  const bool first = RunGuest(guest, device, window, init, target, depth,
                              frames, out_dir + "\\run1-");
  const bool second =
      first && RunGuest(guest, device, window, init, target, depth,
                        kSecondRunFrames, out_dir + "\\run2-");
  target->Release();
  depth->Release();
  Targets().color->Release();
  Targets().depth->Release();
  device->Release();
  d3d9->Release();
  DestroyWindow(window);
  std::printf("result first=%d second=%d\n", first ? 1 : 0, second ? 1 : 0);
  // A normal exit leaves the process stuck in teardown, holding the exe open;
  // nothing is left to save, so end it directly.
  std::fflush(nullptr);
  TerminateProcess(GetCurrentProcess(), first && second ? 0 : 1);
  return 1;
}
