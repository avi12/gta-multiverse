// One guest engine living on the host's Direct3D device: loads the DLL, owns
// the render target it draws into, and shields the host's device state from
// it. All calls must come from the host's render thread, outside BeginScene.

#ifndef GTA_MULTIVERSE_SRC_PORTAL_GUEST_WORLD_H_
#define GTA_MULTIVERSE_SRC_PORTAL_GUEST_WORLD_H_

#include <d3d9.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>

#include "engine_api/engine_api.h"
#include "portal/portal_math.h"

namespace multiverse::portal {

struct GuestPaths {
  std::filesystem::path engine;          // The guest DLL.
  std::filesystem::path game_directory;  // That game's install folder.
  std::filesystem::path log;
};

class GuestWorld {
 public:
  GuestWorld() = default;
  GuestWorld(const GuestWorld&) = delete;
  GuestWorld& operator=(const GuestWorld&) = delete;
  GuestWorld(GuestWorld&&) = delete;
  GuestWorld& operator=(GuestWorld&&) = delete;
  ~GuestWorld() = default;

  struct Exports {
    decltype(&::MultiverseEngineInit) init;
    decltype(&::MultiverseEngineStep) step;
    decltype(&::MultiverseEngineIsReady) is_ready;
    decltype(&::MultiverseEnginePlacePlayer) place_player;
    decltype(&::MultiverseEngineGroundHeight) ground_height;
    decltype(&::MultiverseEngineOnLostDevice) on_lost_device;
    decltype(&::MultiverseEngineOnResetDevice) on_reset_device;
    decltype(&::MultiverseEngineShutdown) shutdown;
  };

  // Everything a running guest consists of, so another DLL can carry it on.
  struct Live {
    Exports exports;
    HMODULE module;
    IDirect3DDevice9* device;
    IDirect3DTexture9* target;
    IDirect3DSurface9* depth;
    std::array<IDirect3DTexture9*, multiverse::kMaxDoors> pictures;
    IDirect3DStateBlock9* host_state;
    UINT width;
    UINT height;
    bool is_running;
  };

  // Gives up the guest without shutting it down, and takes one up.
  Live Detach();
  void Adopt(const Live& live);

  // Boots the guest with a target the size of the current render target.
  // Blocks while the world loads. Returns false and logs why on failure.
  bool Start(const GuestPaths& paths, HWND window, IDirect3DDevice9* device);

  // Advances and renders one guest frame. A guest that faults is abandoned.
  void Step(float dt_seconds, const multiverse::CameraOverride& camera,
            float audio_gain, const multiverse::InputFrame* input = nullptr,
            std::span<const Anchor> doors = {});

  // What door `slot` of the next Step shows: a copy of what the host has
  // rendered so far, or of another guest's frame.
  // `view` is the camera it was rendered with, in this world's coordinates.
  void CaptureRenderTarget(std::size_t slot, const View& view);
  void CapturePicture(std::size_t slot, IDirect3DTexture9* frame,
                      const View& view);

  // Moves the guest's player; only meaningful once IsReady.
  void PlacePlayer(const multiverse::PlayerState& player);

  // The guest's ground under `point`, searching downwards from it.
  std::optional<float> GroundHeight(const Vector3& point);

  // Lets go of everything that would make a device reset fail, and takes it
  // up again once the device is back. Both may be called again and again.
  void LoseDevice();
  void RestoreDevice();

  // Shuts the guest down and releases every device resource, as required
  // before the host resets its device.
  void Stop();

  [[nodiscard]] bool IsRunning() const {
    return is_running_;
  }
  // Loaded but not running: it faulted or failed to start. Starting another
  // engine over what it left behind has crashed the game.
  [[nodiscard]] bool IsBroken() const {
    return module_ != nullptr && !is_running_;
  }
  // True once the guest's player is in control; `player` receives them.
  bool IsReady(multiverse::PlayerState* player) const;
  // The last rendered frame.
  [[nodiscard]] IDirect3DTexture9* Target() const {
    return target_;
  }

 private:
  bool LoadEngine(const std::filesystem::path& engine);
  bool CreateResources();
  void CopyPicture(std::size_t slot, IDirect3DSurface9* source,
                   const View& view);
  void ReleaseResources();

  Exports exports_ = {};
  HMODULE module_ = nullptr;  // A shadow copy of the engine.
  IDirect3DDevice9* device_ = nullptr;
  IDirect3DTexture9* target_ = nullptr;
  IDirect3DSurface9* depth_ = nullptr;
  std::array<IDirect3DTexture9*, multiverse::kMaxDoors> pictures_ = {};
  // The camera of each picture taken; empty until then.
  std::array<std::optional<View>, multiverse::kMaxDoors> picture_views_ = {};
  IDirect3DStateBlock9* host_state_ = nullptr;
  UINT width_ = 0;
  UINT height_ = 0;
  bool is_running_ = false;
};

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_GUEST_WORLD_H_
