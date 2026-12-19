#include "sa/scene_events.h"

#include "core/patch.h"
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

}  // namespace

bool RunAfterWorldRender(SceneCallback callback) {
  after_world = callback;
  return core::RedirectCall("scene", address::kRenderSceneCall, &RenderScene,
                            &original_render_scene);
}

}  // namespace multiverse::sa
