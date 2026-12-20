// Copyright 2026 gta-multiverse authors.
//
// C ABI between the San Andreas host plugin and a guest engine DLL (re3 for
// GTA III, reVC for Vice City). The host owns the window, the Direct3D 9
// device, the clock and the input; a guest advances one frame per call and
// renders into a host-owned render target instead of the backbuffer.
//
// This header is the single source of truth for that contract: both the
// guest DLLs and the host include it, and any change bumps kEngineApiVersion.

#ifndef GTA_MULTIVERSE_SRC_ENGINE_API_ENGINE_API_H_
#define GTA_MULTIVERSE_SRC_ENGINE_API_ENGINE_API_H_

#include <d3d9.h>
#include <stdint.h>

#ifdef GTA_MULTIVERSE_ENGINE_EXPORTS
#define MULTIVERSE_ENGINE_API extern "C" __declspec(dllexport)
#else
#define MULTIVERSE_ENGINE_API extern "C" __declspec(dllimport)
#endif

namespace multiverse {

// Bumped on every incompatible change to the structs or functions below.
constexpr uint32_t kEngineApiVersion = 11;

// Guests take a field of view as the horizontal angle of a screen this shape.
constexpr float kGuestReferenceAspect = 4.0f / 3.0f;

// Number of virtual-key slots in an input frame.
constexpr int kKeyCount = 256;

// Bit flags for InputFrame::mouse_buttons.
enum MouseButton : uint8_t {
  kMouseLeft = 1 << 0,
  kMouseRight = 1 << 1,
  kMouseMiddle = 1 << 2,
};

// Input routed by the host for one frame. Guests must not read the keyboard,
// mouse or pads themselves.
struct InputFrame {
  uint8_t key_down[kKeyCount];  // Nonzero while the virtual key is held.
  int32_t mouse_dx;
  int32_t mouse_dy;
  int32_t wheel_delta;
  uint8_t mouse_buttons;  // MouseButton bits.
  uint8_t has_focus;      // Nonzero when the player is inside this world.
};

// Where the guest camera should look from, in the guest world's coordinates.
// The host computes it from the player's view through the portal.
struct CameraOverride {
  float position[3];
  float forward[3];
  float up[3];
  float fov_degrees;
  // Geometry nearer than this is cut away, so nothing between the camera and
  // the portal shows through it. Zero keeps the guest's own near plane.
  float near_clip;
  uint8_t enabled;  // Zero: the guest uses its own camera.
};

struct InitParams {
  uint32_t api_version;  // Must equal kEngineApiVersion.
  HWND__* window;
  IDirect3DDevice9* device;
  const char* game_directory;  // Absolute path; guests never change the cwd.
  const char* log_path;        // Absolute path for the guest's log file.
  // The render target and depth surface every Step renders into. Steps must
  // pass the same objects; their size is the guest's screen size.
  IDirect3DTexture9* target;
  IDirect3DSurface9* depth;
  uint32_t width;
  uint32_t height;
  uint32_t streaming_budget_mb;
};

// The longest frame a guest's clock is told about. It has to cover stalls and
// time spent in another window: a cutscene's sound plays on through them, so a
// shorter limit leaves its picture behind. Each engine still limits its physics.
constexpr float kMaxStepSeconds = 30.0f;

// The most doorways a guest world holds: one to each other world, San Andreas
// and the other guest, and one to the frame bridge's.
constexpr uint32_t kMaxDoors = 3;

// A doorway to another world, standing in the guest world.
struct ExitDoor {
  float floor[3];
  float heading;  // The way someone walks out through it.
  float width;
  float height;
  // The other world, the size of the guest's target, and the camera it was
  // rendered with, in guest coordinates. That camera may be a frame or two
  // behind the one the doorway is drawn with.
  IDirect3DTexture9* picture;
  float picture_position[3];
  float picture_forward[3];
  float picture_up[3];
  float picture_tan_half_vertical_fov;
};

struct StepParams {
  float dt_seconds;           // Host clock step; guests run no frame limiter.
  IDirect3DTexture9* target;  // Same objects as InitParams.
  IDirect3DSurface9* depth;
  const InputFrame* input;
  const CameraOverride* camera;
  float audio_gain;       // 0..1, set from the distance to the portal.
  const ExitDoor* doors;  // `door_count` of them, at most kMaxDoors.
  uint32_t door_count;
};

// The guest's player and the camera following them, in the guest world's
// coordinates: what has to carry over for a walk through a portal to feel
// unbroken.
struct PlayerState {
  float position[3];
  float heading;  // Radians; 0 faces north, counter-clockwise.
  float gait;     // 0 standing, 1 walking, 2 running; between them, a blend.
  float camera_position[3];
  float camera_forward[3];
  float camera_up[3];
  float camera_tan_half_vertical_fov;
};

}  // namespace multiverse

// Loads the guest world on the calling thread. Returns false on failure; the
// reason is written to InitParams::log_path.
MULTIVERSE_ENGINE_API bool MultiverseEngineInit(
    const multiverse::InitParams* params);

// Advances exactly one frame and renders it into params->target. Never calls
// Present, never pumps window messages, and restores no host device state:
// the host saves and restores around the call.
MULTIVERSE_ENGINE_API bool MultiverseEngineStep(
    const multiverse::StepParams* params);

// After Init a guest plays through its opening cutscenes by itself, skipping
// each one, while the host keeps calling Step. Returns true once the player
// is free to move; `player` (optional) then receives where they stand.
MULTIVERSE_ENGINE_API bool MultiverseEngineIsReady(
    multiverse::PlayerState* player);

// Moves a ready guest's player (and any vehicle they drive) to `player`, facing
// its heading, already moving at its gait and seen from its camera.
MULTIVERSE_ENGINE_API void MultiverseEnginePlacePlayer(
    const multiverse::PlayerState* player);

// The height of the ground under `point` (x, y, z), searching downwards from it; false
// where there is none or its collision is not loaded.
MULTIVERSE_ENGINE_API bool MultiverseEngineGroundHeight(const float* point,
                                                        float* height);

// Called before and after the host resets the device. In between the guest
// holds nothing that would make the reset fail and is not stepped; afterwards
// it draws into the new `target` and `depth`, of Init's size.
MULTIVERSE_ENGINE_API void MultiverseEngineOnLostDevice();
MULTIVERSE_ENGINE_API void MultiverseEngineOnResetDevice(
    IDirect3DTexture9* target, IDirect3DSurface9* depth, uint32_t width,
    uint32_t height);

MULTIVERSE_ENGINE_API void MultiverseEngineShutdown();

#endif  // GTA_MULTIVERSE_SRC_ENGINE_API_ENGINE_API_H_
