// Draws a doorway showing a guest frame into the host's 3D scene.

#ifndef GTA_MULTIVERSE_SRC_PORTAL_PORTAL_RENDERER_H_
#define GTA_MULTIVERSE_SRC_PORTAL_PORTAL_RENDERER_H_

#include <d3d9.h>

#include "portal/portal_math.h"

namespace multiverse::portal {

// A frame of another world, and the camera it was rendered with, expressed in
// the coordinates of the world it is drawn into.
struct Picture {
  IDirect3DTexture9* frame;
  View view;
};

// Call inside the host's scene after its solid geometry, with its view and
// projection transforms still set and a depth-stencil surface bound. The
// picture appears only where the doorway is not hidden by host geometry, and is
// projected from its own camera, so it stays put while the host's turns, and its
// ground (taken to be at the doorway's floor) stays put while the eye moves. `eye`
// is where the host's scene is being seen from, which may have moved since the
// picture was drawn. Leaves the device state as it found it.
void DrawPortal(IDirect3DDevice9* device, const Portal& portal,
                const Picture& picture, const Vector3& eye);

// Sets the fixed-function view and projection transforms for `view`, matching
// a frame `aspect` times as wide as high, so DrawPortal can be called where the
// scene itself was not drawn that way.
void UseView(IDirect3DDevice9* device, const View& view, float aspect,
             float near_clip, float far_clip);

// Covers the whole render target with the guest frame, for a player who has
// walked into that world. Leaves the device state as it found it.
void DrawFullScreen(IDirect3DDevice9* device, IDirect3DTexture9* guest_frame);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_PORTAL_RENDERER_H_
