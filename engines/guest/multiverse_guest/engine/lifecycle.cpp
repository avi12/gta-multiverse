// Copyright 2026 gta-multiverse authors.
//
// The exports that boot and shut down the guest and follow the host's device
// through loss and reset (engine_api/engine_api.h).

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include "Camera.h"
#include "Frontend.h"

#include <d3d9.h>

#include <cstring>

#include <AL/alc.h>

#include "engine_api/engine_api.h"
#include "multiverse_guest/engine/engine_state.h"
#include "multiverse_guest/engine/patched_symbols.h"
#include "multiverse_guest/guest_boot.h"
#include "multiverse_guest/guest_input.h"
#include "multiverse_guest/scoped_directory.h"

namespace multiverse_guest {
namespace {

void CopyPath(char* destination, const char* source) {
  if (!source) {
    destination[0] = '\0';
    return;
  }
  std::strncpy(destination, source, MAX_PATH - 1);
  destination[MAX_PATH - 1] = '\0';
}

}  // namespace
}  // namespace multiverse_guest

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
  // Setting up a game resets the camera's own settings, the mouse sensitivity
  // among them, so the saved ones are read once more.
  FrontEndMenuManager.LoadSettings();
  Log("Init: mouse sensitivity %f", TheCamera.m_fMouseAccelHorzntl);
  state.audio_context = alcGetCurrentContext();
  state.intro.Reset();
  state.is_running = true;
  Log("Init: running %ux%u from %s", state.width, state.height,
      state.game_directory);
  return true;
}

MULTIVERSE_ENGINE_API void MultiverseEngineOnLostDevice() {
  if (!multiverse_guest::State().is_running) {
    return;
  }
  rw::d3d::releaseExternalVideoMemory();
  // The old target would keep the device from resetting.
  multiverse_guest::EngineState& state = multiverse_guest::State();
  if (state.color) {
    state.color->Release();
    state.color = nullptr;
  }
  state.depth = nullptr;
}

MULTIVERSE_ENGINE_API void MultiverseEngineOnResetDevice(
    IDirect3DTexture9* target, IDirect3DSurface9* depth, uint32_t width,
    uint32_t height) {
  multiverse_guest::EngineState& state = multiverse_guest::State();
  const bool is_rejected = !state.is_running || target == nullptr;
  if (is_rejected) {
    return;
  }
  const bool is_resized = width != state.width || height != state.height;
  if (is_resized) {
    multiverse_guest::Log("Reset: size change %ux%u ignored", width, height);
  }
  if (FAILED(target->GetSurfaceLevel(0, &state.color))) {
    multiverse_guest::Log("Reset: target has no surface");
    return;
  }
  state.depth = depth;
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
