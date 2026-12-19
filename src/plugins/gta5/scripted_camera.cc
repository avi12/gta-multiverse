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
    // Streaming leaves the player, who must not fall through unloaded ground.
    player_ = PLAYER::PLAYER_PED_ID();
    ENTITY::FREEZE_ENTITY_POSITION(player_, TRUE);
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
  // The camera stands where the player may: they are not part of the view. Lasts
  // this frame only, so nothing needs putting back.
  NETWORK::SET_ENTITY_LOCALLY_INVISIBLE(player_);
}

void ScriptedCamera::Release() {
  const bool is_idle = camera_ == 0;
  if (is_idle) {
    return;
  }

  CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE);
  CAM::DESTROY_CAM(camera_, FALSE);
  STREAMING::CLEAR_FOCUS();
  ENTITY::FREEZE_ENTITY_POSITION(player_, FALSE);
  camera_ = 0;
  core::Log("gta5: camera released");
}

}  // namespace multiverse::gta5
