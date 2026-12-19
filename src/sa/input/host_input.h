// The player's keyboard and mouse, for handing to a guest world, and the
// switch that keeps CJ still meanwhile. Game thread only.

#ifndef GTA_MULTIVERSE_SRC_SA_INPUT_HOST_INPUT_H_
#define GTA_MULTIVERSE_SRC_SA_INPUT_HOST_INPUT_H_

#include <windows.h>

#include "engine_api/engine_api.h"

namespace multiverse::sa {

// This frame's input, empty while `window` is not in the foreground.
multiverse::InputFrame ReadInput(HWND window);

// Stops CJ from obeying the player, or gives control back.
void FreezePlayer(bool is_frozen);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_INPUT_HOST_INPUT_H_
