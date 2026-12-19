// The natives behind ScriptedCamera.
#include "plugins/gta5/scripted_camera.h"

#include <windows.h>

#include <array>

#include "core/files/log.h"
#include "natives.h"
#include "plugins/gta5/camera_math.h"

namespace multiverse::gta5 {
namespace {

constexpr int kRotationOrder = 2;

}  // namespace

void ScriptedCamera::Drive(const CameraShot& shot) {
  const bool is_starting = camera_ == 0;
  if (is_starting) {
    std::array<char, sizeof("DEFAULT_SCRIPTED_CAMERA")> kind = {
        "DEFAULT_SCRIPTED_CAMERA"};
    camera_ = CAM::CREATE_CAM(kind.data(), TRUE);
    CAM::SET_CAM_ACTIVE(camera_, TRUE);
    CAM::RENDER_SCRIPT_CAMS(TRUE, FALSE, 0, TRUE, FALSE);
    // The game loads the ground in full only near the player, so they wait at
    // the doorway, where they touch nothing.
    player_ = PLAYER::PLAYER_PED_ID();
    const Vector3 home = ENTITY::GET_ENTITY_COORDS(player_, TRUE);
    home_ = {home.x, home.y, home.z};
    ENTITY::FREEZE_ENTITY_POSITION(player_, TRUE);
    ENTITY::SET_ENTITY_COLLISION(player_, FALSE, FALSE);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player_, kDoorwayAnchor.x,
                                        kDoorwayAnchor.y, kDoorwayAnchor.z,
                                        FALSE, FALSE, FALSE);
    // The camera stands where they may: they are not part of the view.
    ENTITY::SET_ENTITY_VISIBLE(player_, FALSE, FALSE);
    core::Log("gta5: camera driven by the bridge");
  }

  const auto& [x, y, z] = shot.position;
  CAM::SET_CAM_COORD(camera_, x, y, z);
  CAM::SET_CAM_ROT(camera_, shot.rotation.pitch, shot.rotation.roll,
                   shot.rotation.yaw, kRotationOrder);
  CAM::SET_CAM_FOV(camera_, shot.vertical_fov);
  CAM::SET_CAM_NEAR_CLIP(camera_, shot.near_clip);
  // SET_FOCUS_POS_AND_VEL, under this SDK's name for it.
  STREAMING::_SET_FOCUS_AREA(x, y, z, 0.0F, 0.0F, 0.0F);
  STREAMING::REQUEST_COLLISION_AT_COORD(x, y, z);
  UI::HIDE_HUD_AND_RADAR_THIS_FRAME();
}

void ScriptedCamera::Release() {
  const bool is_idle = camera_ == 0;
  if (is_idle) {
    return;
  }

  CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);
  CAM::DESTROY_CAM(camera_, FALSE);
  STREAMING::CLEAR_FOCUS();
  ENTITY::SET_ENTITY_COORDS_NO_OFFSET(player_, home_.x, home_.y, home_.z, FALSE,
                                      FALSE, FALSE);
  ENTITY::SET_ENTITY_COLLISION(player_, TRUE, TRUE);
  ENTITY::FREEZE_ENTITY_POSITION(player_, FALSE);
  ENTITY::SET_ENTITY_VISIBLE(player_, TRUE, FALSE);
  camera_ = 0;
  core::Log("gta5: camera released");
}

}  // namespace multiverse::gta5
