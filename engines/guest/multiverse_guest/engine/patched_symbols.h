// Copyright 2026 gta-multiverse authors.
//
// What the engine patches define and the guest calls or sets: librw's external
// device (librw-external-device in re3's patches) and the frame step.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_PATCHED_SYMBOLS_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_PATCHED_SYMBOLS_H_

#include <d3d9.h>

#include <cstdint>

namespace rw {
namespace d3d {
void setExternalDevice(IDirect3D9* d3d9, IDirect3DDevice9* device);
void setExternalTarget(IDirect3DSurface9* color, IDirect3DSurface9* depth,
                       uint32_t width, uint32_t height);
void resyncExternalDevice();
void releaseExternalVideoMemory();
void restoreExternalVideoMemory();
}  // namespace d3d
}  // namespace rw

// Milliseconds the engine's timer advances per frame; negative for its own.
extern float gMultiverseStepMs;

// The game's settings file, relative to its folder, and a re-read of its
// graphics choices (guest-hooks, core/re3.cpp).
extern const char* const gMultiverseIniName;
bool MultiverseGuestReloadGraphics();

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_PATCHED_SYMBOLS_H_
