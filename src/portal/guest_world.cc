#include "portal/guest_world.h"

#include <numbers>
#include <string>

#include "core/files/log.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"

namespace multiverse::portal {
namespace {

// Saves what a guest changes on the shared device and puts it back.
class ScopedHostState {
 public:
  ScopedHostState(IDirect3DDevice9* device, IDirect3DStateBlock9* state)
      : device_(device), state_(state) {
    state_->Capture();
    device_->GetRenderTarget(0, &color_);
    device_->GetDepthStencilSurface(&depth_);
  }
  ~ScopedHostState() {
    // Targets first: setting one resets the viewport the state block holds.
    device_->SetRenderTarget(0, color_);
    device_->SetDepthStencilSurface(depth_);
    state_->Apply();
    if (color_) {
      color_->Release();
    }
    if (depth_) {
      depth_->Release();
    }
  }
  ScopedHostState(const ScopedHostState&) = delete;
  ScopedHostState& operator=(const ScopedHostState&) = delete;
  ScopedHostState(ScopedHostState&&) = delete;
  ScopedHostState& operator=(ScopedHostState&&) = delete;

 private:
  IDirect3DDevice9* device_;
  IDirect3DStateBlock9* state_;
  IDirect3DSurface9* color_ = nullptr;
  IDirect3DSurface9* depth_ = nullptr;
};

// Runs a guest call, turning a crash inside it into `false`. Kept free of
// objects with destructors, which SEH frames cannot unwind.
template <typename Call>
bool Guarded(Call call) {
  __try {
    return call();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return false;
  }
}

}  // namespace

bool GuestWorld::LoadEngine(const std::filesystem::path& engine) {
  const auto copy = core::ShadowCopy(engine);
  module_ = copy.empty() ? nullptr
                         : LoadLibraryExW(copy.c_str(), nullptr,
                                          LOAD_WITH_ALTERED_SEARCH_PATH);
  HMODULE module = module_;
  if (!module) {
    core::Log("guest: cannot load %ls (error %lu)", engine.c_str(),
              GetLastError());
    return false;
  }
  const auto find = [module](auto& function, const char* name) {
    function = core::FunctionFrom<std::remove_reference_t<decltype(function)>>(
        GetProcAddress(module, name));
    return function != nullptr;
  };
  const bool is_missing_exports =
      !find(exports_.init, "MultiverseEngineInit") ||
      !find(exports_.step, "MultiverseEngineStep") ||
      !find(exports_.is_ready, "MultiverseEngineIsReady") ||
      !find(exports_.place_player, "MultiverseEnginePlacePlayer") ||
      !find(exports_.shutdown, "MultiverseEngineShutdown");
  if (is_missing_exports) {
    core::Log("guest: %ls lacks the engine exports", engine.c_str());
    return false;
  }
  return true;
}

bool GuestWorld::CreateResources() {
  IDirect3DSurface9* host_color = nullptr;
  if (FAILED(device_->GetRenderTarget(0, &host_color))) {
    return false;
  }
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  host_color->GetDesc(&desc);
  host_color->Release();
  width_ = desc.Width;
  height_ = desc.Height;
  return SUCCEEDED(device_->CreateTexture(
             width_, height_, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
             D3DPOOL_DEFAULT, &target_, nullptr)) &&
         SUCCEEDED(device_->CreateDepthStencilSurface(
             width_, height_, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, TRUE,
             &depth_, nullptr)) &&
         SUCCEEDED(device_->CreateTexture(
             width_, height_, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8,
             D3DPOOL_DEFAULT, &exit_picture_, nullptr)) &&
         SUCCEEDED(device_->CreateStateBlock(D3DSBT_ALL, &host_state_));
}

void GuestWorld::ReleaseResources() {
  if (host_state_) {
    host_state_->Release();
  }
  if (depth_) {
    depth_->Release();
  }
  if (target_) {
    target_->Release();
  }
  if (exit_picture_) {
    exit_picture_->Release();
  }
  exit_picture_ = nullptr;
  has_exit_picture_ = false;
  host_state_ = nullptr;
  depth_ = nullptr;
  target_ = nullptr;
}

bool GuestWorld::Start(const GuestPaths& paths, HWND window,
                       IDirect3DDevice9* device) {
  if (is_running_) {
    return true;
  }
  device_ = device;
  const bool is_setup_failed = !LoadEngine(paths.engine) || !CreateResources();
  if (is_setup_failed) {
    core::Log("guest: could not set up %ls", paths.engine.c_str());
    ReleaseResources();
    return false;
  }
  const std::string game_directory = paths.game_directory.string();
  const std::string log = paths.log.string();
  multiverse::InitParams init = {};
  init.api_version = multiverse::kEngineApiVersion;
  init.window = window;
  init.device = device_;
  init.game_directory = game_directory.c_str();
  init.log_path = log.c_str();
  init.target = target_;
  init.depth = depth_;
  init.width = width_;
  init.height = height_;
  {
    const ScopedHostState host(device_, host_state_);
    is_running_ = Guarded([&] {
      return exports_.init(&init);
    });
  }
  core::Log("guest: %ls %s", paths.engine.c_str(),
            is_running_ ? "started" : "failed to start");
  if (!is_running_) {
    ReleaseResources();
  }
  return is_running_;
}

void GuestWorld::Step(float dt_seconds,
                      const multiverse::CameraOverride& camera,
                      float audio_gain, const multiverse::InputFrame* input,
                      const Portal* exit_door) {
  if (!is_running_) {
    return;
  }
  multiverse::StepParams step = {};
  step.dt_seconds = dt_seconds;
  step.target = target_;
  step.depth = depth_;
  step.camera = &camera;
  step.input = input;
  step.audio_gain = audio_gain;
  multiverse::ExitDoor way_out = {};
  const bool has_exit_door = exit_door != nullptr && has_exit_picture_;
  if (has_exit_door) {
    const Anchor& anchor = exit_door->guest;
    way_out = {{anchor.floor.x, anchor.floor.y, anchor.floor.z},
               anchor.heading + std::numbers::pi_v<float>,
               exit_door->width,
               exit_door->height,
               exit_picture_};
    step.exit_door = &way_out;
  }
  const ScopedHostState host(device_, host_state_);
  if (!Guarded([&] {
        return exports_.step(&step);
      })) {
    // Its state is unknown after a fault, so it is never called again.
    is_running_ = false;
    core::Log("guest: step failed; portal closed");
  }
}

void GuestWorld::CaptureExitPicture() {
  if (!is_running_) {
    return;
  }
  IDirect3DSurface9* shown = nullptr;
  IDirect3DSurface9* picture = nullptr;
  const bool has_surfaces =
      SUCCEEDED(device_->GetRenderTarget(0, &shown)) &&
      SUCCEEDED(exit_picture_->GetSurfaceLevel(0, &picture));
  if (has_surfaces) {
    has_exit_picture_ = SUCCEEDED(
        device_->StretchRect(shown, nullptr, picture, nullptr, D3DTEXF_NONE));
  }
  if (picture) {
    picture->Release();
  }
  if (shown) {
    shown->Release();
  }
}

void GuestWorld::PlacePlayer(const multiverse::PlayerState& player) {
  if (!is_running_) {
    return;
  }
  const ScopedHostState host(device_, host_state_);
  if (!Guarded([&] {
        exports_.place_player(&player);
        return true;
      })) {
    is_running_ = false;
    core::Log("guest: moving the player failed; portal closed");
  }
}

bool GuestWorld::IsReady(multiverse::PlayerState* player) const {
  return is_running_ && exports_.is_ready(player);
}

void GuestWorld::Stop() {
  if (is_running_) {
    const ScopedHostState host(device_, host_state_);
    Guarded([&] {
      exports_.shutdown();
      return true;
    });
    is_running_ = false;
    // A guest that faulted may still have threads running its code, so only
    // a cleanly stopped one is unloaded.
    FreeLibrary(module_);
    module_ = nullptr;
  }
  ReleaseResources();
}

}  // namespace multiverse::portal
