#include "sa/test_harness.h"

#include <d3d9.h>
#include <psapi.h>
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <iterator>
#include <vector>

#include "core/log.h"
#include "core/patch.h"
#include "sa/addresses.h"
#include "sa/frame_events.h"

namespace multiverse::sa {
namespace {

constexpr int kPresentVtableSlot = 17;
constexpr char kMuted = 0;
constexpr std::uint16_t kBitmapMagic = 0x4D42;  // "BM"
constexpr std::uint16_t kBitsPerPixel = 32;
constexpr DWORD kMillisecondsPerSecond = 1000;
// How far (metres) the player may drift from the vantage point.
constexpr float kVantageSlack = 5.0f;
constexpr DWORD kMenuOpenDelayMs = 3000;
using SwitchScreenFn = char(__thiscall*)(void*, char);
// Ped origin above the ground it stands on.
constexpr float kStandingHeight = 1.0f;
constexpr float kRadiansPerDegree = 3.14159265f / 180.0f;
constexpr DWORD kHeartbeatSeconds = 10;

TestHarnessOptions harness;
core::Address original_present = 0;
core::Address first_present = 0;
DWORD first_present_tick = 0;
DWORD next_capture_tick = 0;
int captures_taken = 0;
// Heartbeat: frames processed and presented since the last log line.
int frames_processed = 0;
int frames_presented = 0;
DWORD next_heartbeat_tick = 0;

using PresentFn = HRESULT(__stdcall*)(IDirect3DDevice9*, const RECT*,
                                      const RECT*, HWND, const RGNDATA*);
using SetVolumeFn = void(__thiscall*)(void*, char);

constexpr int kMaxLoggedExceptions = 2;
constexpr int kStackSlotsScanned = 256;
constexpr int kFramesWalked = 24;
constexpr core::Address kGameCodeBegin = 0x401000;
constexpr core::Address kGameCodeEnd = 0x857000;
int cpp_exceptions_logged = 0;
int access_violations_logged = 0;

constexpr DWORD kMsvcCppException = 0xE06D7363;
constexpr int kCppThrowObjectIndex = 1;
constexpr int kCppThrowInfoIndex = 2;

void LogGameReturnAddresses(const CONTEXT& context) {
  const auto* stack = reinterpret_cast<const core::Address*>(context.Esp);
  for (int slot = 0; slot < kStackSlotsScanned; ++slot) {
    const core::Address value = stack[slot];
    if (value >= kGameCodeBegin && value < kGameCodeEnd) {
      core::Log("  stack+%03X: %08X", slot * sizeof(core::Address), value);
    }
  }
}

// Writes "<module>+<offset>" for a code address.
void DescribeCodeAddress(core::Address address, wchar_t* text, size_t size) {
  HMODULE module = nullptr;
  wchar_t path[MAX_PATH] = L"?";
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                             GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                         reinterpret_cast<LPCWSTR>(address), &module)) {
    GetModuleFileNameW(module, path, MAX_PATH);
  }
  const wchar_t* name = wcsrchr(path, L'\\');
  swprintf_s(text, size, L"%ls+%X", name != nullptr ? name + 1 : path,
             address - reinterpret_cast<core::Address>(module));
}

// Logs the call chain by following saved frame pointers (game code and
// most plugins keep them), so the code that threw can be found.
void LogFrameChain(const CONTEXT& context) {
  core::Address frame = context.Ebp;
  for (int depth = 0; depth < kFramesWalked && frame != 0; ++depth) {
    core::Address next = 0;
    core::Address return_address = 0;
    __try {
      next = reinterpret_cast<const core::Address*>(frame)[0];
      return_address = reinterpret_cast<const core::Address*>(frame)[1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      return;
    }
    wchar_t where[MAX_PATH + 16];
    DescribeCodeAddress(return_address, where, std::size(where));
    core::Log("  frame %2d: %08X %ls", depth, return_address, where);
    if (next <= frame) {
      return;
    }
    frame = next;
  }
}

// Names the module (plugin) that threw a C++ exception and, for
// std::exception, its message: an unhandled one ends in "Runtime Error!".
void LogCppException(const EXCEPTION_RECORD& record) {
  HMODULE module = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     reinterpret_cast<LPCWSTR>(
                         record.ExceptionInformation[kCppThrowInfoIndex]),
                     &module);
  wchar_t name[MAX_PATH] = L"?";
  if (module != nullptr) {
    GetModuleFileNameW(module, name, MAX_PATH);
  }
  const auto* object = reinterpret_cast<const std::exception*>(
      record.ExceptionInformation[kCppThrowObjectIndex]);
  const char* message = "?";
  __try {
    message = object->what();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
  core::Log(
      "test harness: C++ exception thrown by %ls (first chance, may be "
      "caught): %s",
      name, message);
}

// Logs access violations with the game return addresses on the stack, and
// C++ exceptions with their origin, so a crash in an unattended run can be
// traced afterwards.
LONG CALLBACK LogAccessViolation(EXCEPTION_POINTERS* info) {
  const DWORD code = info->ExceptionRecord->ExceptionCode;
  if (code == kMsvcCppException) {
    if (cpp_exceptions_logged++ >= kMaxLoggedExceptions) {
      return EXCEPTION_CONTINUE_SEARCH;
    }
    LogCppException(*info->ExceptionRecord);
    LogFrameChain(*info->ContextRecord);
    return EXCEPTION_CONTINUE_SEARCH;
  }
  if (code != EXCEPTION_ACCESS_VIOLATION ||
      access_violations_logged++ >= kMaxLoggedExceptions) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  const CONTEXT& context = *info->ContextRecord;
  core::Log(
      "test harness: access violation at %08X reading %08X "
      "(eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X)",
      context.Eip,
      static_cast<unsigned>(info->ExceptionRecord->ExceptionInformation[1]),
      context.Eax, context.Ecx, context.Edx, context.Esi, context.Edi);
  LogGameReturnAddresses(context);
  return EXCEPTION_CONTINUE_SEARCH;
}

void Mute() {
  const void* engine = reinterpret_cast<void*>(address::kAudioEngine);
  reinterpret_cast<SetVolumeFn>(address::kSetEffectsMasterVolume)(engine,
                                                                  kMuted);
  reinterpret_cast<SetVolumeFn>(address::kSetMusicMasterVolume)(engine, kMuted);
}

// Writes a top-down 32-bit BMP of an X8R8G8B8/A8R8G8B8 surface.
void WriteBitmap(const std::filesystem::path& path, const D3DLOCKED_RECT& lock,
                 UINT width, UINT height) {
  std::FILE* file = _wfopen(path.c_str(), L"wb");
  if (file == nullptr) {
    return;
  }
  const DWORD row_bytes = width * (kBitsPerPixel / 8);
  BITMAPINFOHEADER info = {};
  info.biSize = sizeof(info);
  info.biWidth = static_cast<LONG>(width);
  info.biHeight = -static_cast<LONG>(height);
  info.biPlanes = 1;
  info.biBitCount = kBitsPerPixel;
  info.biCompression = BI_RGB;
  BITMAPFILEHEADER header = {};
  header.bfType = kBitmapMagic;
  header.bfOffBits = sizeof(header) + sizeof(info);
  header.bfSize = header.bfOffBits + row_bytes * height;
  std::fwrite(&header, sizeof(header), 1, file);
  std::fwrite(&info, sizeof(info), 1, file);
  const auto* bits = static_cast<const std::uint8_t*>(lock.pBits);
  for (UINT row = 0; row < height; ++row) {
    std::fwrite(bits + row * lock.Pitch, row_bytes, 1, file);
  }
  std::fclose(file);
}

void CaptureBackBuffer(IDirect3DDevice9* device) {
  IDirect3DSurface9* back_buffer = nullptr;
  if (FAILED(
          device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer))) {
    return;
  }
  D3DSURFACE_DESC desc = {};
  back_buffer->GetDesc(&desc);
  IDirect3DSurface9* copy = nullptr;
  if (SUCCEEDED(device->CreateOffscreenPlainSurface(
          desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy,
          nullptr)) &&
      SUCCEEDED(device->GetRenderTargetData(back_buffer, copy))) {
    D3DLOCKED_RECT lock = {};
    if (SUCCEEDED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY))) {
      wchar_t name[32];
      swprintf_s(name, L"frame_%02d.bmp", captures_taken);
      WriteBitmap(harness.capture_folder / name, lock, desc.Width, desc.Height);
      copy->UnlockRect();
      core::Log("test harness: captured %ls (%ux%u, format %d)", name,
                desc.Width, desc.Height, desc.Format);
      ++captures_taken;
    }
  }
  if (copy != nullptr) {
    copy->Release();
  }
  back_buffer->Release();
}

HRESULT __stdcall PresentAndCapture(IDirect3DDevice9* device,
                                    const RECT* source, const RECT* dest,
                                    HWND window, const RGNDATA* dirty) {
  // A plugin that hooked Present after us may chain back here; that inner
  // call goes straight to the first Present we replaced.
  static int depth = 0;
  if (depth > 0) {
    return reinterpret_cast<PresentFn>(first_present)(device, source, dest,
                                                      window, dirty);
  }
  ++depth;
  ++frames_presented;
  if (captures_taken < harness.capture_count &&
      GetTickCount() >= next_capture_tick) {
    next_capture_tick = GetTickCount() + harness.capture_interval_seconds *
                                             kMillisecondsPerSecond;
    CaptureBackBuffer(device);
  }
  const HRESULT result = reinterpret_cast<PresentFn>(original_present)(
      device, source, dest, window, dirty);
  --depth;
  return result;
}

// Hooks Present in the device's table, and again whenever a plugin
// replaces the device or takes over the slot (WidescreenFix does).
void KeepPresentHooked() {
  auto* device = *reinterpret_cast<IDirect3DDevice9**>(address::kD3D9Device);
  if (device == nullptr) {
    return;
  }
  auto* vtable = *reinterpret_cast<core::Address**>(device);
  core::Address& slot = vtable[kPresentVtableSlot];
  if (slot == reinterpret_cast<core::Address>(&PresentAndCapture)) {
    return;
  }
  core::ReplaceImport("IDirect3DDevice9::Present",
                      reinterpret_cast<core::Address>(&slot),
                      &PresentAndCapture, &original_present);
  if (first_present != 0) {
    return;
  }
  first_present = original_present;
  first_present_tick = GetTickCount();
  next_capture_tick = GetTickCount() +
                      harness.capture_interval_seconds * kMillisecondsPerSecond;
}

// Logs every loaded module whose file name ends in ".asi".
void LogLoadedPlugins() {
  HMODULE modules[512];
  DWORD bytes = 0;
  if (!EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules),
                          &bytes)) {
    return;
  }
  for (DWORD i = 0; i < bytes / sizeof(HMODULE); ++i) {
    wchar_t path[MAX_PATH] = {};
    GetModuleFileNameW(modules[i], path, MAX_PATH);
    const std::filesystem::path file(path);
    if (_wcsicmp(file.extension().c_str(), L".asi") == 0) {
      core::Log("test harness: plugin loaded: %ls", file.filename().c_str());
    }
  }
}

void HoldClock() {
  if (harness.clock_hour < 0) {
    return;
  }
  *reinterpret_cast<std::uint8_t*>(address::kClockHours) =
      static_cast<std::uint8_t>(harness.clock_hour);
  *reinterpret_cast<std::uint8_t*>(address::kClockMinutes) = 0;
}

// Puts the player on the ground at the vantage point, facing the view,
// whenever something (the prologue skip, a fall) has moved them away.
void HoldVantage() {
  if (!harness.vantage || first_present == 0) {
    return;
  }
  const Vector3& spot = *harness.vantage;
  Vector3 goal = spot;
  if (const auto ground = GroundHeight(spot)) {
    goal.z = *ground + kStandingHeight;
  }
  const Vector3 at = PlayerPosition();
  const float dx = at.x - goal.x;
  const float dy = at.y - goal.y;
  const float dz = at.z - goal.z;
  if (dx * dx + dy * dy + dz * dz < kVantageSlack * kVantageSlack) {
    return;
  }
  TeleportPlayer(goal);
  TurnPlayer(harness.vantage_heading * kRadiansPerDegree);
}

// Opens the pause menu shortly after rendering starts, then switches it to
// the requested page, so a capture shows (and exercises) that page.
void OpenMenuPage() {
  static int step = 0;
  if (harness.menu_page < 0 || first_present == 0 || step > 1) {
    return;
  }
  if (step == 0 && GetTickCount() - first_present_tick >= kMenuOpenDelayMs) {
    *reinterpret_cast<bool*>(address::kMenuStartUpRequested) = true;
    step = 1;
    core::Log("test harness: opening the pause menu");
  } else if (step == 1 && *reinterpret_cast<bool*>(address::kMenuActive)) {
    reinterpret_cast<SwitchScreenFn>(address::kMenuSwitchToNewScreen)(
        reinterpret_cast<void*>(address::kFrontEndMenuManager),
        static_cast<char>(harness.menu_page));
    step = 2;
    core::Log("test harness: menu page %d", harness.menu_page);
  }
}

// Shows whether the game still simulates and presents frames, so a hang
// can be told apart from a capture problem.
void LogHeartbeat() {
  ++frames_processed;
  const DWORD now = GetTickCount();
  if (now < next_heartbeat_tick) {
    return;
  }
  if (next_heartbeat_tick != 0) {
    core::Log("test harness: heartbeat: %d frames processed, %d presented",
              frames_processed, frames_presented);
  }
  frames_processed = 0;
  frames_presented = 0;
  next_heartbeat_tick = now + kHeartbeatSeconds * kMillisecondsPerSecond;
}

void OnFrame() {
  static bool plugins_logged = false;
  if (!plugins_logged) {
    plugins_logged = true;
    LogLoadedPlugins();
  }
  LogHeartbeat();
  HoldClock();
  HoldVantage();
  OpenMenuPage();
  Mute();
  KeepPresentHooked();
}

}  // namespace

bool InstallTestHarness(const TestHarnessOptions& options) {
  harness = options;
  AddVectoredExceptionHandler(1, &LogAccessViolation);
  std::error_code error;
  std::filesystem::create_directories(harness.capture_folder, error);
  return RunEveryFrame(&OnFrame);
}

}  // namespace multiverse::sa
