// The primary monitor as the user has it set up right now.

#ifndef GTA_MULTIVERSE_SRC_CORE_MONITOR_H_
#define GTA_MULTIVERSE_SRC_CORE_MONITOR_H_

#include <windows.h>

namespace multiverse::core {

struct MonitorInfo {
  RECT bounds;
  // Refresh rate of the current display mode; 0 if Windows does not say.
  int refresh_hz;
};

MonitorInfo PrimaryMonitor();

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_MONITOR_H_
