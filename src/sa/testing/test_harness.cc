// Test builds only: muting, frame capture, vantage point and plugin list.

#include "sa/testing/test_harness.h"

#include <d3d9.h>
#include <psapi.h>
#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <iterator>
#include <numbers>
#include <vector>

#include "core/files/bitmap.h"
#include "core/files/log.h"
#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"
#include "sa/boot/single_instance.h"
#include "sa/hooks/frame_events.h"
#include "sa/testing/exception_log.h"

namespace multiverse::sa {
namespace {

constexpr int kPresentVtableSlot = 17;
constexpr char kMuted = 0;
constexpr DWORD kMillisecondsPerSecond = 1000;
// How far (metres) the player may drift from the vantage point.
constexpr float kVantageSlack = 5.0f;
constexpr DWORD kMenuOpenDelayMs = 3000;
using SwitchScreenFn = char(__thiscall*)(void*, char);
// Ped origin above the ground it stands on.
constexpr float kStandingHeight = 1.0f;
constexpr float kRadiansPerDegree = std::numbers::pi_v<float> / 180.0f;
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

void Mute() {
  core::FromAddress<SetVolumeFn>(address::kSetEffectsMasterVolume)(
      core::FromAddress<void*>(address::kAudioEngine), kMuted);
  core::FromAddress<SetVolumeFn>(address::kSetMusicMasterVolume)(
      core::FromAddress<void*>(address::kAudioEngine), kMuted);
}

void CaptureBackBuffer(IDirect3DDevice9* device) {
  IDirect3DSurface9* back_buffer = nullptr;
  if (FAILED(
          device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back_buffer))) {
    return;
  }
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  back_buffer->GetDesc(&desc);
  wchar_t name[32];
  swprintf_s(name, L"frame_%02d.bmp", captures_taken);
  if (core::SaveSurface(harness.capture_folder / name, device, back_buffer)) {
    core::Log("test harness: captured %ls (%ux%u, format %d)", name, desc.Width,
              desc.Height, desc.Format);
    ++captures_taken;
  }
  back_buffer->Release();
}

HRESULT __stdcall PresentAndCapture(IDirect3DDevice9* device,
                                    const RECT* source, const RECT* dest,
                                    HWND window, const RGNDATA* dirty) {
  // A plugin that hooked Present after us may chain back here; that inner
  // call goes straight to the first Present we replaced.
  static int depth = 0;
  const bool is_reentrant = depth > 0;
  if (is_reentrant) {
    return core::FromAddress<PresentFn>(first_present)(device, source, dest,
                                                       window, dirty);
  }
  ++depth;
  ++frames_presented;
  const bool is_capture_due = captures_taken < harness.capture_count &&
                              GetTickCount() >= next_capture_tick;
  if (is_capture_due) {
    next_capture_tick = GetTickCount() + harness.capture_interval_seconds *
                                             kMillisecondsPerSecond;
    CaptureBackBuffer(device);
  }
  const HRESULT result = core::FromAddress<PresentFn>(original_present)(
      device, source, dest, window, dirty);
  --depth;
  return result;
}

// Hooks Present in the device's table, and again whenever a plugin
// replaces the device or takes over the slot (WidescreenFix does).
void KeepPresentHooked() {
  auto* device = *core::FromAddress<IDirect3DDevice9**>(address::kD3D9Device);
  if (!device) {
    return;
  }
  auto* vtable = *core::FromAddress<core::Address**>(core::AddressOf(device));
  core::Address& slot = vtable[kPresentVtableSlot];
  const bool is_hooked = slot == core::AddressOf(&PresentAndCapture);
  if (is_hooked) {
    return;
  }
  core::ReplaceImport("IDirect3DDevice9::Present", core::AddressOf(&slot),
                      &PresentAndCapture, &original_present);
  const bool has_first_present = first_present != 0;
  if (has_first_present) {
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
    const bool is_plugin = _wcsicmp(file.extension().c_str(), L".asi") == 0;
    if (is_plugin) {
      core::Log("test harness: plugin loaded: %ls", file.filename().c_str());
    }
  }
}

void HoldClock() {
  const bool is_clock_free = harness.clock_hour < 0;
  if (is_clock_free) {
    return;
  }
  *core::FromAddress<std::uint8_t*>(address::kClockHours) =
      static_cast<std::uint8_t>(harness.clock_hour);
  *core::FromAddress<std::uint8_t*>(address::kClockMinutes) = 0;
}

// Puts the player on the ground at the vantage point, facing the view,
// whenever something (the prologue skip, a fall) has moved them away.
void HoldVantage() {
  const bool is_vantage_off = !harness.vantage || first_present == 0;
  if (is_vantage_off) {
    return;
  }
  const Vector3& spot = *harness.vantage;
  Vector3 goal = spot;
  if (const auto ground = GroundHeight(spot)) {
    goal.z = *ground + kStandingHeight;
  }
  const Vector3 position = PlayerPosition();
  const float delta_x = position.x - goal.x;
  const float delta_y = position.y - goal.y;
  const float delta_z = position.z - goal.z;
  const bool is_at_vantage =
      delta_x * delta_x + delta_y * delta_y + delta_z * delta_z <
      kVantageSlack * kVantageSlack;
  if (is_at_vantage) {
    return;
  }
  TeleportPlayer(goal);
  TurnPlayer(harness.vantage_heading * kRadiansPerDegree);
}

// Opens the pause menu shortly after rendering starts, then switches it to
// the requested page, so a capture shows (and exercises) that page.
void OpenMenuPage() {
  static int step = 0;
  const bool is_menu_done =
      harness.menu_page < 0 || first_present == 0 || step > 1;
  if (is_menu_done) {
    return;
  }
  const bool is_menu_ready =
      step == 1 && *core::FromAddress<bool*>(address::kMenuActive);
  const bool is_open_due =
      step == 0 && GetTickCount() - first_present_tick >= kMenuOpenDelayMs;
  if (is_open_due) {
    *core::FromAddress<bool*>(address::kMenuStartUpRequested) = true;
    step = 1;
    core::Log("test harness: opening the pause menu");
  } else if (is_menu_ready) {
    core::FromAddress<SwitchScreenFn>(address::kMenuSwitchToNewScreen)(
        core::FromAddress<void*>(address::kFrontEndMenuManager),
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
  const bool is_too_soon = now < next_heartbeat_tick;
  if (is_too_soon) {
    return;
  }
  const bool has_previous_heartbeat = next_heartbeat_tick != 0;
  if (has_previous_heartbeat) {
    core::Log("test harness: heartbeat: %d frames processed, %d presented",
              frames_processed, frames_presented);
  }
  frames_processed = 0;
  frames_presented = 0;
  next_heartbeat_tick = now + kHeartbeatSeconds * kMillisecondsPerSecond;
}

void OnFrame() {
  static bool has_logged_plugins = false;
  if (!has_logged_plugins) {
    has_logged_plugins = true;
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
  LogExceptions();
  RelaxSingleInstance(true);
  std::error_code error;
  std::filesystem::create_directories(harness.capture_folder, error);
  return RunEveryFrame(&OnFrame);
}

}  // namespace multiverse::sa
