// A callback run inside the frame's scene, right after the world is drawn.

#ifndef GTA_MULTIVERSE_SRC_SA_HOOKS_SCENE_EVENTS_H_
#define GTA_MULTIVERSE_SRC_SA_HOOKS_SCENE_EVENTS_H_

namespace multiverse::sa {

using SceneCallback = void (*)();

// Registers the one `callback`. Must be called from DllMain. Returns false if
// the hook failed.
bool RunAfterWorldRender(SceneCallback callback);

// Like RunAfterWorldRender, but after the HUD and menus are drawn too.
bool RunAfterHud(SceneCallback callback);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_HOOKS_SCENE_EVENTS_H_
