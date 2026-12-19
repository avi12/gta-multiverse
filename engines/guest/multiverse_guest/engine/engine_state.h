// Copyright 2026 gta-multiverse authors.
//
// The one running guest: its state, its log and its render target, shared by
// the exports in this directory.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_ENGINE_STATE_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_ENGINE_STATE_H_

#include <d3d9.h>

#include <AL/alc.h>

#include <cstdint>

#include "engine_api/engine_api.h"
#include "multiverse_guest/intro_skip.h"

namespace multiverse_guest {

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
  multiverse::ExitDoor doors[multiverse::kMaxDoors];
  uint32_t door_count;
  float audio_gain;
  // This guest's own: several guests share one OpenAL library.
  ALCcontext* audio_context;
  IntroSkip intro;
  // The ini as last read, and when to look at it again.
  FILETIME ini_written;
  ULONGLONG next_ini_poll;
};

EngineState& State();

// Appends a printf-style line to the host's log file, if it gave one.
void Log(const char* format, ...);

// Points librw at the host's colour and depth surfaces.
void BindTarget();

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_ENGINE_STATE_H_
