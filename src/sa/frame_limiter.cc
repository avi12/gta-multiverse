#include "sa/frame_limiter.h"

#include <cstdint>

#include "core/log.h"
#include "core/monitor.h"
#include "core/patch.h"
#include "sa/addresses.h"
#include "sa/startup.h"

namespace multiverse::sa {
namespace {

constexpr std::uint8_t kJmpShort = 0xEB;
constexpr std::uint8_t kNop = 0x90;
// From kFrameLimiterCheck to the limiter (0x748D81) past a 2-byte jmp.
constexpr std::uint8_t kToLimiter = 0x1D;
// Used when Windows does not report the monitor's refresh rate.
constexpr int kFallbackFps = 60;

int requested_fps = kMonitorRefreshRate;

// RsInitialise sets the cap before plugins can; set ours once it has run.
void SetFrameCap() {
  int fps = requested_fps;
  if (fps == kMonitorRefreshRate) {
    fps = core::PrimaryMonitor().refresh_hz;
    if (fps == 0) fps = kFallbackFps;
  }
  *reinterpret_cast<int*>(address::kRsGlobalMaxFps) = fps;
  core::Log("frame limiter: %d fps", fps);
}

}  // namespace

bool InstallFrameLimiter(int fps) {
  requested_fps = fps;
  const bool always = core::PatchBytes(
      "always limit frames", address::kFrameLimiterCheck,
      {0x38, 0x1D, 0x94, 0x67, 0xBA, 0x00, 0x75, 0x17},
      {kJmpShort, kToLimiter, kNop, kNop, kNop, kNop, kNop, kNop});
  return RunOnceWindowExists(&SetFrameCap) && always;
}

}  // namespace multiverse::sa
