// Copyright 2026 gta-multiverse authors.
//
// The export that advances the guest by one host frame: clock, camera, doorway,
// input and audio, then one engine frame.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include <AL/alc.h>

#include "DMAudio.h"
#include "Frontend.h"
#include "PlayerPed.h"
#include "World.h"
#include "engine_api/engine_api.h"
#include "multiverse_guest/audio_device.h"
#include "multiverse_guest/engine/engine_state.h"
#include "multiverse_guest/engine/graphics_watch.h"
#include "multiverse_guest/engine/patched_symbols.h"
#include "multiverse_guest/guest_boot.h"
#include "multiverse_guest/guest_input.h"
#include "multiverse_guest/scoped_directory.h"

namespace multiverse_guest {
namespace {

constexpr float kMillisecondsPerSecond = 1000.0f;
// Longest step the engine's clock takes; it clips its physics step itself.
constexpr float kMaxStepMs =
    multiverse::kMaxStepSeconds * kMillisecondsPerSecond;
// The intro runs unseen, so it may run faster than the host's clock.
constexpr float kIntroStepMs = 50.0f;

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

}  // namespace
}  // namespace multiverse_guest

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
  state.door_count = Min(params->door_count, multiverse::kMaxDoors);
  for (uint32_t i_door = 0; i_door < state.door_count; ++i_door) {
    state.doors[i_door] = params->doors[i_door];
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
  const bool has_moved_audio =
      multiverse_guest::FollowDefaultAudioDevice(state.audio_context);
  if (has_moved_audio) {
    multiverse_guest::Log("Audio: playing on the default device");
  }

  multiverse_guest::ApplyGraphicsEdits();

  multiverse_guest::BindTarget();
  rw::d3d::resyncExternalDevice();
  MultiverseGuestFrame();
  return true;
}

#endif  // MULTIVERSE_GUEST
