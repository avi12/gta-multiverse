// Per-frame callbacks, run after the game's own update (CGame::Process).

#ifndef GTA_MULTIVERSE_SRC_SA_HOOKS_FRAME_EVENTS_H_
#define GTA_MULTIVERSE_SRC_SA_HOOKS_FRAME_EVENTS_H_

namespace multiverse::sa {

using FrameCallback = void (*)();

// Registers `callback` to run every frame, in registration order. Must be
// called from DllMain. Returns false if the hook failed.
bool RunEveryFrame(FrameCallback callback);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_HOOKS_FRAME_EVENTS_H_
