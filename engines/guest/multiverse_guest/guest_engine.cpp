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

#include "Camera.h"
#include "DMAudio.h"
#include "Draw.h"
#include "Frontend.h"
#include "World.h"
#include "engine_api/engine_api.h"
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

struct EngineState {
  bool running;
  char game_dir[MAX_PATH];
  char log_path[MAX_PATH];
  IDirect3DSurface9* color;
  IDirect3DSurface9* depth;
  uint32_t width;
  uint32_t height;
  multiverse::CameraOverride camera;
  float audio_gain;
  IntroSkip intro;
};

EngineState& State() {
  static EngineState state;
  return state;
}

void Log(const char* format, ...) {
  const EngineState& state = State();
  if (state.log_path[0] == '\0') {
    return;
  }
  FILE* file = std::fopen(state.log_path, "a");
  if (file == nullptr) {
    return;
  }
  va_list args;
  va_start(args, format);
  std::vfprintf(file, format, args);
  va_end(args);
  std::fputc('\n', file);
  std::fclose(file);
}

void CopyPath(char* destination, const char* source) {
  if (source == nullptr) {
    destination[0] = '\0';
    return;
  }
  std::strncpy(destination, source, MAX_PATH - 1);
  destination[MAX_PATH - 1] = '\0';
}

void ApplyAudioGain(float gain) {
  EngineState& state = State();
  if (gain < 0.0f) {
    gain = 0.0f;
  }
  if (gain > 1.0f) {
    gain = 1.0f;
  }
  if (gain == state.audio_gain) {
    return;
  }
  state.audio_gain = gain;
  DMAudio.SetEffectsMasterVolume(
      static_cast<uint8>(FrontEndMenuManager.m_PrefsSfxVolume * gain));
  DMAudio.SetMusicMasterVolume(
      static_cast<uint8>(FrontEndMenuManager.m_PrefsMusicVolume * gain));
}

void BindTarget() {
  const EngineState& state = State();
  rw::d3d::setExternalTarget(state.color, state.depth, state.width,
                             state.height);
}

}  // namespace
}  // namespace multiverse_guest

// Read by Idle() to draw only the world.
bool MultiverseGuestIsPortalView() {
  return multiverse_guest::State().camera.enabled != 0;
}

// Called by CCamera::Process after it has placed the camera.
bool MultiverseGuestOverrideCamera(CMatrix& matrix) {
  const multiverse::CameraOverride& camera = multiverse_guest::State().camera;
  // The game's own near plane, to restore after a portal view.
  static float own_near_clip = 0.0f;
  const bool clip = camera.enabled != 0 && camera.near_clip > 0.0f;
  if (clip) {
    if (own_near_clip == 0.0f) {
      own_near_clip = RwCameraGetNearClipPlane(TheCamera.m_pRwCamera);
    }
    RwCameraSetNearClipPlane(TheCamera.m_pRwCamera, camera.near_clip);
  } else if (own_near_clip != 0.0f) {
    RwCameraSetNearClipPlane(TheCamera.m_pRwCamera, own_near_clip);
    own_near_clip = 0.0f;
  }
  if (camera.enabled == 0) {
    return false;
  }
  const CVector forward(camera.forward[0], camera.forward[1],
                        camera.forward[2]);
  const CVector up(camera.up[0], camera.up[1], camera.up[2]);
  matrix.GetForward() = forward;
  matrix.GetUp() = up;
  matrix.GetRight() = CrossProduct(up, forward);
  matrix.GetPosition() =
      CVector(camera.position[0], camera.position[1], camera.position[2]);
  CDraw::SetFOV(camera.fov_degrees);
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngine_Init(
    const multiverse::InitParams* params) {
  using multiverse_guest::Log;
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (params == nullptr || state.running) {
    return false;
  }
  std::memset(&state, 0, sizeof(state));
  multiverse_guest::CopyPath(state.log_path, params->log_path);
  if (params->api_version != multiverse::kEngineApiVersion ||
      params->device == nullptr || params->target == nullptr ||
      params->game_dir == nullptr) {
    Log("Init: bad parameters (api %u)", params->api_version);
    return false;
  }
  multiverse_guest::CopyPath(state.game_dir, params->game_dir);
  state.depth = params->depth;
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

  multiverse_guest::ScopedDirectory directory(state.game_dir);
  const bool booted =
      MultiverseGuestBoot(params->window, GetModuleHandleA(nullptr),
                          state.width, state.height) != FALSE;
  if (d3d9 != nullptr) {
    d3d9->Release();
  }
  if (!booted) {
    Log("Init: boot failed in %s", state.game_dir);
    return false;
  }
  state.intro.Reset();
  state.running = true;
  Log("Init: running %ux%u from %s", state.width, state.height, state.game_dir);
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngine_Step(
    const multiverse::StepParams* params) {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (params == nullptr || !state.running) {
    return false;
  }
  multiverse_guest::ScopedDirectory directory(state.game_dir);

  float step_ms = params->dt_seconds * multiverse_guest::kMillisecondsPerSecond;
  if (step_ms < 0.0f) {
    step_ms = 0.0f;
  }
  if (step_ms > multiverse_guest::kMaxStepMs) {
    step_ms = multiverse_guest::kMaxStepMs;
  }
  if (!state.intro.finished()) {
    step_ms = multiverse_guest::kIntroStepMs;
  }
  gMultiverseStepMs = step_ms;

  if (params->camera != nullptr) {
    state.camera = *params->camera;
  } else {
    state.camera.enabled = 0;
  }
  const bool was_in_intro = !state.intro.finished();
  const multiverse::InputFrame* intro_input = state.intro.NextInput();
  multiverse_guest::ApplyInputFrame(intro_input != nullptr ? intro_input
                                                           : params->input);
  if (was_in_intro && state.intro.finished()) {
    const CVector at = FindPlayerCoors();
    multiverse_guest::Log("Intro: done, player at %.2f %.2f %.2f heading %.3f",
                          at.x, at.y, at.z, FindPlayerHeading());
  }
  multiverse_guest::ApplyAudioGain(params->audio_gain);

  multiverse_guest::BindTarget();
  rw::d3d::resyncExternalDevice();
  MultiverseGuestFrame();
  return true;
}

MULTIVERSE_ENGINE_API bool MultiverseEngine_IsReady(
    multiverse::PlayerState* player) {
  const multiverse_guest::EngineState& state = multiverse_guest::State();
  if (!state.running || !state.intro.finished()) {
    return false;
  }
  if (player != nullptr) {
    const CVector at = FindPlayerCoors();
    player->position[0] = at.x;
    player->position[1] = at.y;
    player->position[2] = at.z;
    player->heading = FindPlayerHeading();
  }
  return true;
}

MULTIVERSE_ENGINE_API void MultiverseEngine_OnLostDevice() {
  if (!multiverse_guest::State().running) {
    return;
  }
  rw::d3d::releaseExternalVideoMemory();
}

MULTIVERSE_ENGINE_API void MultiverseEngine_OnResetDevice(uint32_t width,
                                                          uint32_t height) {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (!state.running) {
    return;
  }
  if (width != state.width || height != state.height) {
    multiverse_guest::Log("Reset: size change %ux%u ignored", width, height);
  }
  multiverse_guest::BindTarget();
  rw::d3d::restoreExternalVideoMemory();
}

MULTIVERSE_ENGINE_API void MultiverseEngine_Shutdown() {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (!state.running) {
    return;
  }
  {
    multiverse_guest::ScopedDirectory directory(state.game_dir);
    multiverse_guest::ResetInput();
    MultiverseGuestShutdown();
  }
  rw::d3d::setExternalDevice(nullptr, nullptr);
  if (state.color != nullptr) {
    state.color->Release();
  }
  gMultiverseStepMs = -1.0f;
  multiverse_guest::Log("Shutdown: done");
  state.running = false;
  state.color = nullptr;
}

#endif  // MULTIVERSE_GUEST
