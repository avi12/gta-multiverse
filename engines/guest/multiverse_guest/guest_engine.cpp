// Copyright 2026 gta-multiverse authors.
//
// The gta-multiverse guest-engine exports (engine_api/engine_api.h), shared by
// the GTA III and Vice City engines.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include <d3d9.h>

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <memory>

#include "AnimBlendAssociation.h"
#include "AnimManager.h"
#include "Camera.h"
#include "DMAudio.h"
#include "Draw.h"
#include "Frontend.h"
#include "General.h"
#include "RpAnimBlend.h"
#include "World.h"
#include "engine_api/engine_api.h"
#include <AL/alc.h>

#include "PlayerPed.h"
#include "Vehicle.h"
#include "multiverse_guest/exit_door.h"
#include "multiverse_guest/guest_boot.h"
#include "multiverse_guest/guest_input.h"
#include "multiverse_guest/intro_skip.h"
#include "multiverse_guest/scoped_directory.h"

namespace rw {
namespace d3d {
void setExternalDevice(IDirect3D9* d3d9, IDirect3DDevice9* device);
void setExternalTarget(IDirect3DSurface9* color, IDirect3DSurface9* depth,
                       uint32 width, uint32 height);
void resyncExternalDevice();
void releaseExternalVideoMemory();
void restoreExternalVideoMemory();
}  // namespace d3d
}  // namespace rw

extern float gMultiverseStepMs;

namespace multiverse_guest {
namespace {

constexpr float kMillisecondsPerSecond = 1000.0f;
// Longest step the guest simulates, so a host hitch can't explode physics.
constexpr float kMaxStepMs = 100.0f;
// The intro runs unseen, so it may run faster than the host's clock.
constexpr float kIntroStepMs = 50.0f;
// A blend rate that finishes within one frame.
constexpr float kInstantBlend = 1000.0f;

struct EngineState {
  bool is_running;
  char game_directory[MAX_PATH];
  char log_path[MAX_PATH];
  IDirect3DDevice9* device;
  IDirect3DSurface9* color;
  IDirect3DSurface9* depth;
  uint32_t width;
  uint32_t height;
  multiverse::CameraOverride camera;
  multiverse::ExitDoor exit_door;  // Valid while `has_exit_door`.
  bool has_exit_door;
  float audio_gain;
  // This guest's own: several guests share one OpenAL library.
  ALCcontext* audio_context;
  IntroSkip intro;
};

EngineState& State() {
  static EngineState state;
  return state;
}

void Log(const char* format, ...) {
  const EngineState& state = State();
  const bool is_log_off = state.log_path[0] == '\0';
  if (is_log_off) {
    return;
  }
  const std::unique_ptr<FILE, decltype(&std::fclose)> file(
      std::fopen(state.log_path, "a"), &std::fclose);
  if (!file) {
    return;
  }
  va_list args = nullptr;
  va_start(args, format);
  std::vfprintf(file.get(), format, args);
  va_end(args);
  std::fputc('\n', file.get());
}

void CopyPath(char* destination, const char* source) {
  if (!source) {
    destination[0] = '\0';
    return;
  }
  std::strncpy(destination, source, MAX_PATH - 1);
  destination[MAX_PATH - 1] = '\0';
}

void ApplyAudioGain(float gain) {
  EngineState& state = State();
  const bool is_below_silence = gain < 0.0f;
  if (is_below_silence) {
    gain = 0.0f;
  }
  const bool is_above_full = gain > 1.0f;
  if (is_above_full) {
    gain = 1.0f;
  }
  const bool is_unchanged = gain == state.audio_gain;
  if (is_unchanged) {
    return;
  }
  state.audio_gain = gain;
  DMAudio.SetEffectsMasterVolume(static_cast<uint8>(
      static_cast<float>(FrontEndMenuManager.m_PrefsSfxVolume) * gain));
  DMAudio.SetMusicMasterVolume(static_cast<uint8>(
      static_cast<float>(FrontEndMenuManager.m_PrefsMusicVolume) * gain));
}

void BindTarget() {
  const EngineState& state = State();
  rw::d3d::setExternalTarget(state.color, state.depth, state.width,
                             state.height);
}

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

// Read by Idle() to draw only the world.
bool MultiverseGuestIsPortalView() {
  return multiverse_guest::State().camera.enabled != 0;
}

// Called by Idle() once the world is drawn, before the HUD: puts the doorway
// back to the host into the scene, hidden by whatever stands in front of it.
void MultiverseGuestAfterWorld() {
  const multiverse_guest::EngineState& state = multiverse_guest::State();
  const bool is_without_door = !state.has_exit_door;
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
  multiverse_guest::DrawExitDoor(state.device, state.exit_door, scene);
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

MULTIVERSE_ENGINE_API bool MultiverseEngineInit(
    const multiverse::InitParams* params) {
  using multiverse_guest::Log;
  multiverse_guest::EngineState& state = multiverse_guest::State();
  const bool is_rejected = params == nullptr || state.is_running;
  if (is_rejected) {
    return false;
  }
  std::memset(&state, 0, sizeof(state));
  multiverse_guest::CopyPath(state.log_path, params->log_path);
  const bool is_bad_request =
      params->api_version != multiverse::kEngineApiVersion ||
      params->device == nullptr || params->target == nullptr ||
      params->game_directory == nullptr;
  if (is_bad_request) {
    Log("Init: bad parameters (api %u)", params->api_version);
    return false;
  }
  multiverse_guest::CopyPath(state.game_directory, params->game_directory);
  state.depth = params->depth;
  state.device = params->device;
  state.width = params->width;
  state.height = params->height;
  state.audio_gain = 1.0f;
  if (FAILED(params->target->GetSurfaceLevel(0, &state.color))) {
    Log("Init: target has no surface");
    return false;
  }
  IDirect3D9* d3d9 = nullptr;
  params->device->GetDirect3D(&d3d9);
  rw::d3d::setExternalDevice(d3d9, params->device);
  multiverse_guest::BindTarget();

  const multiverse_guest::ScopedDirectory directory(state.game_directory);
  const bool has_booted =
      MultiverseGuestBoot(params->window, GetModuleHandleA(nullptr),
                          state.width, state.height) != FALSE;
  if (d3d9) {
    d3d9->Release();
  }
  if (!has_booted) {
    Log("Init: boot failed in %s", state.game_directory);
    return false;
  }
  state.audio_context = alcGetCurrentContext();
  state.intro.Reset();
  state.is_running = true;
  Log("Init: running %ux%u from %s", state.width, state.height,
      state.game_directory);
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngineStep(
    const multiverse::StepParams* params) {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  const bool is_rejected = params == nullptr || !state.is_running;
  if (is_rejected) {
    return false;
  }
  const multiverse_guest::ScopedDirectory directory(state.game_directory);

  float step_ms = params->dt_seconds * multiverse_guest::kMillisecondsPerSecond;
  const bool is_negative_step = step_ms < 0.0f;
  if (is_negative_step) {
    step_ms = 0.0f;
  }
  const bool is_long_step = step_ms > multiverse_guest::kMaxStepMs;
  if (is_long_step) {
    step_ms = multiverse_guest::kMaxStepMs;
  }
  if (!state.intro.IsFinished()) {
    step_ms = multiverse_guest::kIntroStepMs;
  }
  gMultiverseStepMs = step_ms;

  if (params->camera) {
    state.camera = *params->camera;
  } else {
    state.camera.enabled = 0;
  }
  state.has_exit_door = params->exit_door != nullptr;
  if (state.has_exit_door) {
    state.exit_door = *params->exit_door;
  }
  const bool is_in_intro = !state.intro.IsFinished();
  const multiverse::InputFrame* intro_input = state.intro.NextInput();
  multiverse_guest::ApplyInputFrame(intro_input != nullptr ? intro_input
                                                           : params->input);
  const bool has_just_finished_intro = is_in_intro && state.intro.IsFinished();
  if (has_just_finished_intro) {
    const CVector position = FindPlayerCoors();
    multiverse_guest::Log("Intro: done, player at %.2f %.2f %.2f heading %.3f",
                          position.x, position.y, position.z,
                          FindPlayerHeading());
  }
  alcMakeContextCurrent(state.audio_context);
  multiverse_guest::ApplyAudioGain(params->audio_gain);

  multiverse_guest::BindTarget();
  rw::d3d::resyncExternalDevice();
  MultiverseGuestFrame();
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngineIsReady(
    multiverse::PlayerState* player) {
  const multiverse_guest::EngineState& state = multiverse_guest::State();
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
    const CCam& cam = TheCamera.Cams[TheCamera.ActiveCam];
    multiverse_guest::Store(cam.Source, player->camera_position);
    multiverse_guest::Store(cam.Front, player->camera_forward);
  }
  return true;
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

MULTIVERSE_ENGINE_API void MultiverseEngineOnLostDevice() {
  if (!multiverse_guest::State().is_running) {
    return;
  }
  rw::d3d::releaseExternalVideoMemory();
}

MULTIVERSE_ENGINE_API void MultiverseEngineOnResetDevice(uint32_t width,
                                                         uint32_t height) {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (!state.is_running) {
    return;
  }
  const bool is_resized = width != state.width || height != state.height;
  if (is_resized) {
    multiverse_guest::Log("Reset: size change %ux%u ignored", width, height);
  }
  multiverse_guest::BindTarget();
  rw::d3d::restoreExternalVideoMemory();
}

MULTIVERSE_ENGINE_API void MultiverseEngineShutdown() {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (!state.is_running) {
    return;
  }
  {
    const multiverse_guest::ScopedDirectory directory(state.game_directory);
    multiverse_guest::ResetInput();
    MultiverseGuestShutdown();
  }
  rw::d3d::setExternalDevice(nullptr, nullptr);
  if (state.color) {
    state.color->Release();
  }
  gMultiverseStepMs = -1.0f;
  multiverse_guest::Log("Shutdown: done");
  state.is_running = false;
  state.color = nullptr;
}

#endif  // MULTIVERSE_GUEST
