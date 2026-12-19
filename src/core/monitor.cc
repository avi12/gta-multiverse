// Reads the primary monitor's rectangle and refresh rate.

#include "core/monitor.h"

namespace multiverse::core {

MonitorInfo PrimaryMonitor() {
  MONITORINFOEXW info = {};
  info.cbSize = sizeof(info);
  GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info);
  DEVMODEW mode = {.dmSize = sizeof(DEVMODEW)};
  // 0 and 1 mean "the hardware default"; treat them as unknown.
  constexpr DWORD kDefaultRefresh = 1;
  int refresh_hz = 0;
  const bool has_refresh_rate =
      EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) !=
          FALSE &&
      mode.dmDisplayFrequency > kDefaultRefresh;
  if (has_refresh_rate) {
    refresh_hz = static_cast<int>(mode.dmDisplayFrequency);
  }
  return {.bounds = info.rcMonitor, .refresh_hz = refresh_hz};
}

}  // namespace multiverse::core
