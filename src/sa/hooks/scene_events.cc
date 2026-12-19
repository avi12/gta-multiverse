// Hooks the world and HUD render calls for the render callbacks.

#include "sa/hooks/scene_events.h"

#include "core/memory/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

using RenderSceneFn = void(__cdecl*)();
core::Address original_render_scene = 0;
SceneCallback after_world = nullptr;

void __cdecl RenderScene() {
  core::FromAddress<RenderSceneFn>(original_render_scene)();
  after_world();
}

core::Address original_render_hud = 0;
SceneCallback after_hud = nullptr;

void __cdecl RenderHud() {
  core::FromAddress<RenderSceneFn>(original_render_hud)();
  after_hud();
}

}  // namespace

bool RunAfterHud(SceneCallback callback) {
  after_hud = callback;
  return core::RedirectCall("hud", address::kRender2dStuffCall, &RenderHud,
                            &original_render_hud);
}

bool RunAfterWorldRender(SceneCallback callback) {
  after_world = callback;
  return core::RedirectCall("scene", address::kRenderSceneCall, &RenderScene,
                            &original_render_scene);
}

}  // namespace multiverse::sa
