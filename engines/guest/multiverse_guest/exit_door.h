// Copyright 2026 gta-multiverse authors.
//
// Draws the doorway back to the host. Kept apart from the engine's own sources
// so the shared portal code can use a newer C++ than they build with; this
// header must stay plain enough for both.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_EXIT_DOOR_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_EXIT_DOOR_H_

#include "engine_api/engine_api.h"

namespace multiverse_guest {

// The camera the engine drew its scene with.
struct SceneCamera {
  float position[3];
  float forward[3];
  float up[3];
  float tan_half_vertical_fov;
  float aspect;
  float near_clip;
  float far_clip;
};

// Call after the scene, with its depth buffer still bound.
void DrawExitDoor(IDirect3DDevice9* device, const multiverse::ExitDoor& way_out,
                  const SceneCamera& camera);

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_EXIT_DOOR_H_
