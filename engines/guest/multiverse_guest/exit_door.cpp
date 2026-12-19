// Copyright 2026 gta-multiverse authors.
//
// Draws the doorway back to the host with the shared portal renderer. Built as
// C++20, unlike the rest of the guest.

#ifdef MULTIVERSE_GUEST

#include "multiverse_guest/exit_door.h"

#include "portal/portal_math.h"
#include "portal/portal_renderer.h"

namespace multiverse_guest {
void DrawExitDoor(IDirect3DDevice9* device, const multiverse::ExitDoor& way_out,
                  const SceneCamera& camera) {
  multiverse::portal::Portal door;
  door.host = {multiverse::core::Load(way_out.floor), way_out.heading};
  door.width = way_out.width;
  door.height = way_out.height;
  const multiverse::portal::View view = {
      multiverse::core::Load(camera.position),
      multiverse::core::Load(camera.forward), multiverse::core::Load(camera.up),
      camera.tan_half_vertical_fov};
  const bool is_behind = !multiverse::portal::IsInFront(door, view);
  if (is_behind) {
    return;
  }
  multiverse::portal::UseView(device, view, camera.aspect, camera.near_clip,
                              camera.far_clip);
  const multiverse::portal::Picture picture = {
      way_out.picture,
      {multiverse::core::Load(way_out.picture_position),
       multiverse::core::Load(way_out.picture_forward),
       multiverse::core::Load(way_out.picture_up),
       way_out.picture_tan_half_vertical_fov}};
  multiverse::portal::DrawPortal(device, door, picture, view.position);
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
