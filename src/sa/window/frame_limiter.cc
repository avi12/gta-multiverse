// Applies the frame cap after RenderWare initialises.

#include "sa/window/frame_limiter.h"

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "core/monitor.h"
#include "sa/addresses.h"
#include "sa/hooks/startup.h"

namespace multiverse::sa {
namespace {

// Used when Windows does not report the monitor's refresh rate.
constexpr int kFallbackFps = 60;

int requested_fps = kMonitorRefreshRate;

// RsInitialise sets the cap before plugins can; set ours once it has run.
void SetFrameCap() {
  int fps = requested_fps;
  const bool is_monitor_rate = fps == kMonitorRefreshRate;
  if (is_monitor_rate) {
    fps = core::PrimaryMonitor().refresh_hz;
    const bool is_rate_unknown = fps == 0;
    if (is_rate_unknown) {
      fps = kFallbackFps;
    }
  }
  *core::FromAddress<int*>(address::kRsGlobalMaxFps) = fps;
  core::Log("frame limiter: %d fps", fps);
}

}  // namespace

// The limiter's own code is left alone: WidescreenFix finds and rewrites it,
// and crashes if it has changed first.
bool InstallFrameLimiter(int fps) {
  requested_fps = fps;
  return RunOnceWindowExists(&SetFrameCap);
}

}  // namespace multiverse::sa
