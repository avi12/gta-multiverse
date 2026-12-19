// One frame of the portals, according to which world the player is in.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_FRAMES_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_FRAMES_H_

#include <d3d9.h>
#include <windows.h>

#include "plugins/portals/gameplay_api.h"
#include "plugins/portals/session.h"

namespace multiverse::portals {

// Runs the guests for this frame and takes the player through any doorway they
// walked into.
void Play(Session& session, float seconds);

// After San Andreas has drawn its world: its doorways, or its picture for the
// guest the player is in.
void DrawInHostWorld(Session& session);

// After its HUD: the guest the player is in covers the screen.
void DrawOverHost(Session& session);

// Brings the player home and shuts the guests down, ahead of a swap.
void Close(Session& session);

// The rows of doorways, carried across a swap.
void KeepRows(const Session& session, KeptRows& kept);
void RestoreRows(Session& session, const KeptRows& kept);

IDirect3DDevice9* Device();
HWND GameWindow();

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_FRAMES_H_
