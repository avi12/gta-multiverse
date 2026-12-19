// Copyright 2026 gta-multiverse authors.
//
// Draws the doorway back to the host with the shared portal renderer. Built as
// C++20, unlike the rest of the guest.

#ifdef MULTIVERSE_GUEST

#include "multiverse_guest/exit_door.h"

#include "portal/portal_math.h"
#include "portal/portal_renderer.h"

namespace multiverse_guest {
namespace {

multiverse::portal::Vector3 Load(const float* values) {
  return {values[0], values[1], values[2]};
}

}  // namespace

void DrawExitDoor(IDirect3DDevice9* device, const multiverse::ExitDoor& way_out,
                  const SceneCamera& camera) {
  multiverse::portal::Portal door;
  door.host = {Load(way_out.floor), way_out.heading};
  door.width = way_out.width;
  door.height = way_out.height;
  const multiverse::portal::View view = {Load(camera.position),
                                         Load(camera.forward), Load(camera.up),
                                         camera.tan_half_vertical_fov};
  const bool is_behind = !multiverse::portal::IsInFront(door, view);
  if (is_behind) {
    return;
  }
  multiverse::portal::UseView(device, view, camera.aspect, camera.near_clip,
                              camera.far_clip);
  const multiverse::portal::Picture picture = {
      way_out.picture,
      {Load(way_out.picture_position), Load(way_out.picture_forward),
       Load(way_out.picture_up), way_out.picture_tan_half_vertical_fov}};
  multiverse::portal::DrawPortal(device, door, picture);
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
