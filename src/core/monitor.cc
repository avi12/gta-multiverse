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
  if (EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode) &&
      mode.dmDisplayFrequency > kDefaultRefresh) {
    refresh_hz = static_cast<int>(mode.dmDisplayFrequency);
  }
  return {.bounds = info.rcMonitor, .refresh_hz = refresh_hz};
}

}  // namespace multiverse::core
