// The natives behind Visit.
#include "plugins/gta5/visit/visit.h"

#include <windows.h>

#include <cmath>
#include <numbers>

#include "core/files/log.h"
#include "core/keys.h"
#include "core/windows/foreground.h"
#include "main.h"
#include "natives.h"
#include "plugins/gta5/visit/doorstep.h"
#include "portal/portal_math.h"

namespace multiverse::gta5 {
namespace {

constexpr ULONGLONG kCollisionMilliseconds = 5000;
constexpr float kGroundSearchAbove = 2.0F;
constexpr float kGroundReach = 10.0F;
constexpr int kPlaceHotkey = VK_F7;
constexpr float kDegreesPerRadian = 180.0F / std::numbers::pi_v<float>;
constexpr float kHalfTurnDegrees = 180.0F;
constexpr int kCylinderMarker = 1;
constexpr float kPostWidth = 0.3F;
constexpr int kMarkerGreen = 229;
constexpr int kMarkerBlue = 255;
constexpr int kMarkerAlpha = 180;

void Stand(Ped ped, const portal::Vector3& at) {
  ENTITY::SET_ENTITY_COORDS_NO_OFFSET(ped, at.x, at.y, at.z, FALSE, FALSE,
                                      FALSE);
}

void AwaitCollision(Ped ped, const portal::Vector3& at) {
  const ULONGLONG deadline = GetTickCount64() + kCollisionMilliseconds;
  bool is_loading = true;
  while (is_loading) {
    STREAMING::REQUEST_COLLISION_AT_COORD(at.x, at.y, at.z);
    WAIT(0);
    is_loading = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(ped) == FALSE &&
                 GetTickCount64() < deadline;
  }
}

// Two posts at the doorway's sides.
void DrawDoorway(const portal::Anchor& doorway) {
  const portal::Vector3 forward = portal::Facing(doorway.heading);
  const float half = portal::kDoorwayWidth / 2.0F;
  for (const float side : {-half, half}) {
    GRAPHICS::DRAW_MARKER(kCylinderMarker, doorway.floor.x + (forward.y * side),
                          doorway.floor.y - (forward.x * side), doorway.floor.z,
                          0.0F, 0.0F, 0.0F, 0.0F, 0.0F, 0.0F, kPostWidth,
                          kPostWidth, portal::kDoorwayHeight, 0, kMarkerGreen,
                          kMarkerBlue, kMarkerAlpha, FALSE, FALSE, 0, FALSE,
                          nullptr, nullptr, FALSE);
  }
}

portal::Vector3 PositionOf(Ped ped) {
  const Vector3 at = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
  return {at.x, at.y, at.z};
}

}  // namespace

void Visit::Arrive(float heading) {
  const Ped ped = PLAYER::PLAYER_PED_ID();
  doorway_ = ReturnDoorway(heading);
  portal::Vector3 at = ArrivalPoint(doorway_);
  ENTITY::FREEZE_ENTITY_POSITION(ped, TRUE);
  Stand(ped, at);
  AwaitCollision(ped, at);
  float ground = 0.0F;
  const bool is_grounded =
      GAMEPLAY::GET_GROUND_Z_FOR_3D_COORD(at.x, at.y, at.z + kGroundSearchAbove,
                                          &ground, FALSE) != FALSE &&
      std::abs(ground - doorway_.floor.z) < kGroundReach;
  if (is_grounded) {
    at.z += ground - doorway_.floor.z;
    doorway_.floor.z = ground;
    Stand(ped, at);
  }

  // The doorway faces back; the player faces on.
  ENTITY::SET_ENTITY_HEADING(
      ped, (doorway_.heading * kDegreesPerRadian) - kHalfTurnDegrees);
  CAM::SET_GAMEPLAY_CAM_RELATIVE_HEADING(0.0F);
  ENTITY::FREEZE_ENTITY_POSITION(ped, FALSE);
  last_position_ = at;
  is_active_ = true;
  has_been_in_front_ = false;
  core::Log("gta5: the player arrived at %.2f %.2f %.2f", at.x, at.y, at.z);
}

void Visit::PlaceDoorwayOnHotkey(DWORD front) {
  const bool is_focused = front == GetCurrentProcessId();
  const bool is_down =
      is_focused && core::IsKeyHeld(GetAsyncKeyState(kPlaceHotkey));
  const bool is_new_press = is_down && !is_hotkey_held_;
  is_hotkey_held_ = is_down;
  if (!is_new_press) {
    return;
  }
  const Ped ped = PLAYER::PLAYER_PED_ID();
  const Vector3 forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(ped);
  doorway_ = DoorwayAhead(PositionOf(ped), {forward.x, forward.y, 0.0F});
  last_position_ = PositionOf(ped);
  core::Log("gta5: doorway back at %.2f %.2f %.2f", doorway_.floor.x,
            doorway_.floor.y, doorway_.floor.z);
}

bool Visit::Update(DWORD host_process) {
  const DWORD front = core::ForegroundProcess();
  has_been_in_front_ = has_been_in_front_ || front == GetCurrentProcessId();
  const bool is_abandoned = has_been_in_front_ && front == host_process;
  if (is_abandoned) {
    is_active_ = false;
    core::Log("gta5: the host is in front again, visit over");
    return false;
  }

  PlaceDoorwayOnHotkey(front);
  DrawDoorway(doorway_);
  const portal::Vector3 before = last_position_;
  last_position_ = PositionOf(PLAYER::PLAYER_PED_ID());
  const bool has_walked_back =
      portal::Crossed(doorway_, portal::kDoorwayWidth, before, last_position_);
  if (has_walked_back) {
    is_active_ = false;
    core::Log("gta5: the player walked back");
  }

  return has_walked_back;
}

}  // namespace multiverse::gta5
