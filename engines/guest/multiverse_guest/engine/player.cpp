// Copyright 2026 gta-multiverse authors.
//
// The exports that report where the player is and put them somewhere else, with
// their stride and camera.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include "AnimBlendAssociation.h"
#include "AnimManager.h"
#include "Camera.h"
#include "Draw.h"
#include "General.h"
#include "PlayerPed.h"
#include "RpAnimBlend.h"
#include "Streaming.h"
#include "Vehicle.h"
#include "World.h"
#include "engine_api/engine_api.h"
#include "multiverse_guest/audio_device.h"
#include "multiverse_guest/engine/engine_state.h"

namespace multiverse_guest {
namespace {

// Halves a field of view.
constexpr float kHalf = 0.5f;

// A blend rate that finishes within one frame.
constexpr float kInstantBlend = 1000.0f;

void Store(const CVector& vector, float* out) {
  out[0] = vector.x;
  out[1] = vector.y;
  out[2] = vector.z;
}

CVector Load(const float* values) {
  return {values[0], values[1], values[2]};
}

void FadeOut(RpClump* clump, AnimationId animation) {
  CAnimBlendAssociation* playing =
      RpAnimBlendClumpGetAssociation(clump, animation);
  const bool is_absent = playing == nullptr;
  if (is_absent) {
    return;
  }
  playing->flags |= ASSOC_DELETEFADEDOUT;
  playing->blendDelta = -kInstantBlend;
}

// Puts the ped straight into its walk or run cycle. Left to itself the game
// starts from idle with a first-step animation, which reads as a stop.
void StartMoving(CPlayerPed* ped, float gait) {
  constexpr float kRunningGait = 2.0f;
  constexpr float kWalkingGait = 1.0f;
  const float pace = Min(gait, kRunningGait);
  ped->m_fMoveSpeed = pace;
  const bool is_standing = pace <= 0.0f;
  if (is_standing) {
    return;
  }
  RpClump* clump = ped->GetClump();
  FadeOut(clump, ANIM_STD_IDLE);
  FadeOut(clump, ANIM_STD_STARTWALK);
  CAnimBlendAssociation* walk = CAnimManager::BlendAnimation(
      clump, ped->m_animGroup, ANIM_STD_WALK, kInstantBlend);
  CAnimBlendAssociation* run = CAnimManager::BlendAnimation(
      clump, ped->m_animGroup, ANIM_STD_RUN, kInstantBlend);
  const float running = Max(pace - kWalkingGait, 0.0f);
  walk->blendAmount = 1.0f - running;
  walk->blendDelta = 0.0f;
  walk->SetRun();
  run->blendAmount = running;
  run->blendDelta = 0.0f;
  run->SetRun();
  const bool is_running_pace = pace > kWalkingGait;
  ped->m_nMoveState = is_running_pace ? PEDMOVE_RUN : PEDMOVE_WALK;
}

// Hands the follow camera its viewpoint; it carries on from there.
void PlaceCamera(const multiverse::PlayerState& player) {
  CCam& cam = TheCamera.Cams[TheCamera.ActiveCam];
  const CVector front = Load(player.camera_forward);
  const bool has_no_view = front.MagnitudeSqr() == 0.0f;
  if (has_no_view) {
    return;
  }
  // The two games measure Beta opposite ways round, so read which this one
  // uses off the camera as it stands.
  const float alignment =
      cam.Front.x * Cos(cam.Beta) + cam.Front.y * Sin(cam.Beta);
  const bool is_reversed = alignment < 0.0f;
  const float sign = is_reversed ? -1.0f : 1.0f;
  cam.Source = Load(player.camera_position);
  cam.Front = front;
  cam.Beta = CGeneral::GetATanOfXY(sign * front.x, sign * front.y);
  cam.Alpha = Asin(front.z);
  cam.ResetStatics = false;
}

}  // namespace
}  // namespace multiverse_guest

MULTIVERSE_ENGINE_API bool MultiverseEngineIsReady(
    multiverse::PlayerState* player) {
  const multiverse_guest::EngineState& state = multiverse_guest::State();
  // Here rather than in Step: the host asks every guest each frame, but steps
  // only those it can see, and the rest must change device too.
  const bool has_moved_audio =
      state.is_running &&
      multiverse_guest::FollowDefaultAudioDevice(state.audio_context);
  if (has_moved_audio) {
    multiverse_guest::Log("Audio: playing on the default device");
  }
  const bool is_loading = !state.is_running || !state.intro.IsFinished();
  if (is_loading) {
    return false;
  }
  if (player) {
    const CVector position = FindPlayerCoors();
    player->position[0] = position.x;
    player->position[1] = position.y;
    player->position[2] = position.z;
    player->heading = FindPlayerHeading();
    const CPlayerPed* ped = FindPlayerPed();
    player->gait = ped->m_fMoveSpeed;
    // The camera the frame is drawn with: during a sweep (out of a car) the
    // active mode's own camera is already at the sweep's end.
    multiverse_guest::Store(TheCamera.GetPosition(), player->camera_position);
    multiverse_guest::Store(TheCamera.GetForward(), player->camera_forward);
    multiverse_guest::Store(TheCamera.GetUp(), player->camera_up);
    // Cars and cutscenes have their own lens.
    player->camera_tan_half_vertical_fov =
        Tan(DEGTORAD(CDraw::GetFOV()) * multiverse_guest::kHalf) /
        multiverse::kGuestReferenceAspect;
  }
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngineGroundHeight(const float* point,
                                                        float* height) {
  const bool is_unanswerable = !multiverse_guest::State().is_running ||
                               point == nullptr || height == nullptr;
  if (is_unanswerable) {
    return false;
  }
  bool is_found = false;
  *height =
      CWorld::FindGroundZFor3DCoord(point[0], point[1], point[2], &is_found);
  return is_found;
}

MULTIVERSE_ENGINE_API void MultiverseEnginePlacePlayer(
    const multiverse::PlayerState* player) {
  CPlayerPed* ped = FindPlayerPed();
  const bool is_unplaceable = !multiverse_guest::State().is_running ||
                              player == nullptr || ped == nullptr;
  if (is_unplaceable) {
    return;
  }
  const CVector position(player->position[0], player->position[1],
                         player->position[2]);
  // Somewhere far off has to be loaded, or the player falls through it.
  CStreaming::LoadScene(position);
  if (CVehicle* vehicle = FindPlayerVehicle()) {
    vehicle->Teleport(position);
  } else {
    ped->Teleport(position);
    ped->m_fRotationCur = player->heading;
    ped->m_fRotationDest = player->heading;
    ped->SetHeading(player->heading);
  }
  const bool is_on_foot = FindPlayerVehicle() == nullptr;
  if (is_on_foot) {
    multiverse_guest::StartMoving(ped, player->gait);
  }
  multiverse_guest::PlaceCamera(*player);
}

#endif  // MULTIVERSE_GUEST
