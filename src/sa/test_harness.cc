#include "sa/test_harness.h"

#include <d3d9.h>
#include <psapi.h>
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <exception>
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

TestHarnessOptions harness;
core::Address original_present = 0;
DWORD next_capture_tick = 0;
int captures_taken = 0;

using PresentFn = HRESULT(__stdcall*)(IDirect3DDevice9*, const RECT*,
                                      const RECT*, HWND, const RGNDATA*);
using SetVolumeFn = void(__thiscall*)(void*, char);

constexpr int kMaxLoggedExceptions = 2;
constexpr int kStackSlotsScanned = 256;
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
  if (module != nullptr) GetModuleFileNameW(module, name, MAX_PATH);
  const auto* object = reinterpret_cast<const std::exception*>(
      record.ExceptionInformation[kCppThrowObjectIndex]);
  const char* message = "?";
  __try {
    message = object->what();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
  }
  core::Log("test harness: C++ exception thrown by %ls: %s", name, message);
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
    LogGameReturnAddresses(*info->ContextRecord);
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
  void* engine = reinterpret_cast<void*>(address::kAudioEngine);
  reinterpret_cast<SetVolumeFn>(address::kSetEffectsMasterVolume)(engine,
                                                                  kMuted);
  reinterpret_cast<SetVolumeFn>(address::kSetMusicMasterVolume)(engine, kMuted);
}

// Writes a top-down 32-bit BMP of an X8R8G8B8/A8R8G8B8 surface.
void WriteBitmap(const std::filesystem::path& path, const D3DLOCKED_RECT& lock,
                 UINT width, UINT height) {
  std::FILE* file = _wfopen(path.c_str(), L"wb");
  if (file == nullptr) return;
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
  if (copy != nullptr) copy->Release();
  back_buffer->Release();
}

HRESULT __stdcall PresentAndCapture(IDirect3DDevice9* device,
                                    const RECT* source, const RECT* dest,
                                    HWND window, const RGNDATA* dirty) {
  if (captures_taken < harness.capture_count &&
      GetTickCount() >= next_capture_tick) {
    next_capture_tick = GetTickCount() + harness.capture_interval_seconds *
                                             kMillisecondsPerSecond;
    CaptureBackBuffer(device);
  }
  return reinterpret_cast<PresentFn>(original_present)(device, source, dest,
                                                       window, dirty);
}

void HookPresentOnce() {
  if (original_present != 0) return;
  auto* device = *reinterpret_cast<IDirect3DDevice9**>(address::kD3D9Device);
  if (device == nullptr) return;
  auto* vtable = *reinterpret_cast<core::Address**>(device);
  const core::Address slot =
      reinterpret_cast<core::Address>(&vtable[kPresentVtableSlot]);
  core::ReplaceImport("IDirect3DDevice9::Present", slot, &PresentAndCapture,
                      &original_present);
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
  if (harness.clock_hour < 0) return;
  *reinterpret_cast<std::uint8_t*>(address::kClockHours) =
      static_cast<std::uint8_t>(harness.clock_hour);
  *reinterpret_cast<std::uint8_t*>(address::kClockMinutes) = 0;
}

void OnFrame() {
  static bool plugins_logged = false;
  if (!plugins_logged) {
    plugins_logged = true;
    LogLoadedPlugins();
  }
  HoldClock();
  Mute();
  HookPresentOnce();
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
