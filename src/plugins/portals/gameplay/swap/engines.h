// Starting the guests, and restarting those whose engine was rebuilt.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_SWAP_ENGINES_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_SWAP_ENGINES_H_

#include <d3d9.h>
#include <windows.h>

#include "plugins/portals/session.h"

namespace multiverse::portals {

// Starts a guest from the engine DLL as it is now on disk.
void StartGuest(World& world, HWND window, IDirect3DDevice9* device);

// True when an engine DLL was rebuilt since its guest started. Looks at most
// once a second.
bool HasRebuiltEngine(Session& session);

// Restarts each guest whose engine was rebuilt.
void RestartRebuiltEngines(Session& session, HWND window,
                           IDirect3DDevice9* device);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_SWAP_ENGINES_H_
