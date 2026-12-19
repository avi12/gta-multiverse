// Copyright 2026 gta-multiverse authors.
//
// Hooks the patched engine calls while drawing: portal view, doorway and
// camera override.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include "Camera.h"
#include "Draw.h"
#include "postfx.h"

#include "multiverse_guest/engine/engine_state.h"
#include "multiverse_guest/exit_door.h"

// Read by Idle() to draw only the world.
bool MultiverseGuestIsPortalView() {
  return multiverse_guest::State().camera.enabled != 0;
}

// Called by Idle() once the world is drawn, before the HUD: puts the doorways
// to the other worlds into the scene, hidden by whatever stands in front of it.
void MultiverseGuestAfterWorld() {
  const multiverse_guest::EngineState& state = multiverse_guest::State();
  const bool is_without_door = state.door_count == 0;
  if (is_without_door) {
    return;
  }
  const RwCamera* const camera = TheCamera.m_pRwCamera;
  const RwMatrix* frame = RwFrameGetLTM(RwCameraGetFrame(camera));
  const RwV2d* window = RwCameraGetViewWindow(camera);
  const multiverse_guest::SceneCamera scene = {
      {frame->pos.x, frame->pos.y, frame->pos.z},
      {frame->at.x, frame->at.y, frame->at.z},
      {frame->up.x, frame->up.y, frame->up.z},
      window->y,
      window->x / window->y,
      RwCameraGetNearClipPlane(camera),
      RwCameraGetFarClipPlane(camera)};
  for (uint32_t i_door = 0; i_door < state.door_count; ++i_door) {
    multiverse_guest::DrawExitDoor(state.device, state.doors[i_door], scene);
  }
}

// Called by Idle() for a portal view: the world's colour filter, without the
// trail of earlier frames, which a doorway's moving camera would smear.
void MultiverseGuestRenderColourFilter() {
  const auto own_motion_blur = CPostFX::MotionBlurOn;
  CPostFX::MotionBlurOn = false;
  TheCamera.RenderMotionBlur();
  CPostFX::MotionBlurOn = own_motion_blur;
}

// Called by CCamera::Process after it has placed the camera.
bool MultiverseGuestOverrideCamera(CMatrix& matrix) {
  const multiverse::CameraOverride& camera = multiverse_guest::State().camera;
  // The game's own near plane, to restore after a portal view.
  static float own_near_clip = 0.0f;
  const bool should_clip = camera.enabled != 0 && camera.near_clip > 0.0f;
  const bool has_stale_near_clip = !should_clip && own_near_clip != 0.0f;
  if (should_clip) {
    const bool is_near_clip_unsaved = own_near_clip == 0.0f;
    if (is_near_clip_unsaved) {
      own_near_clip = RwCameraGetNearClipPlane(TheCamera.m_pRwCamera);
    }
    RwCameraSetNearClipPlane(TheCamera.m_pRwCamera, camera.near_clip);
  } else if (has_stale_near_clip) {
    RwCameraSetNearClipPlane(TheCamera.m_pRwCamera, own_near_clip);
    own_near_clip = 0.0f;
  }
  const bool is_camera_free = camera.enabled == 0;
  if (is_camera_free) {
    return false;
  }
  const CVector forward(camera.forward[0], camera.forward[1],
                        camera.forward[2]);
  const CVector upward(camera.up[0], camera.up[1], camera.up[2]);
  matrix.GetForward() = forward;
  matrix.GetUp() = upward;
  matrix.GetRight() = CrossProduct(upward, forward);
  matrix.GetPosition() =
      CVector(camera.position[0], camera.position[1], camera.position[2]);
  CDraw::SetFOV(camera.fov_degrees);
  return true;
}

#endif  // MULTIVERSE_GUEST
