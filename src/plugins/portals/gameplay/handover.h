// Passes the running guests from a gameplay DLL to the one replacing it, so a
// swap leaves the other games as they are: same place, same settings.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HANDOVER_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HANDOVER_H_

#include <windows.h>

#include "plugins/portals/session.h"

namespace multiverse::portals {

// Leaves `session`'s guests running, noted on `window`. Between frames.
void HandOver(Session& session, HWND window);

// Takes up what HandOver left on `window`, if anything.
void TakeOver(Session& session, HWND window);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_HANDOVER_H_
