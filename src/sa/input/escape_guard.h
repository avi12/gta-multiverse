// Keeps Escape from San Andreas while the player is in another game, so its
// pause menu stays shut and the other game's opens instead.

#ifndef GTA_MULTIVERSE_SRC_SA_INPUT_ESCAPE_GUARD_H_
#define GTA_MULTIVERSE_SRC_SA_INPUT_ESCAPE_GUARD_H_

#include <windows.h>

namespace multiverse::sa {

// Call on the game thread each frame with the game `window`. The guard removes
// itself when its DLL unloads.
void GuardEscape(HWND window, bool should_guard);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_INPUT_ESCAPE_GUARD_H_
