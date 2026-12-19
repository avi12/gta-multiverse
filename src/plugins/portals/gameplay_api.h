// The C ABI of multiverse_gameplay.dll, the swappable half of the portals.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_

#include <windows.h>

#include "plugins/portals/session.h"

extern "C" {

// True if the DLL was built for this session layout. It then logs to `log`.
__declspec(dllexport) bool MultiverseGameplayAttach(std::uint32_t version,
                                                    std::size_t session_size,
                                                    const wchar_t* log);
// Between frames.
__declspec(dllexport) void MultiverseGameplayFrame(
    multiverse::portals::Session* session);
// Inside the scene, after the world.
__declspec(dllexport) void MultiverseGameplayAfterWorld(
    multiverse::portals::Session* session);
// Inside the scene, after the HUD.
__declspec(dllexport) void MultiverseGameplayAfterHud(
    multiverse::portals::Session* session);
}

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_
