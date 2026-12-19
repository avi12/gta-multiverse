#include "portal/guest_world.h"

#include <string>

#include "core/log.h"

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
    if (color_ != nullptr) {
      color_->Release();
    }
    if (depth_ != nullptr) {
      depth_->Release();
    }
  }
  ScopedHostState(const ScopedHostState&) = delete;
  ScopedHostState& operator=(const ScopedHostState&) = delete;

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
  const HMODULE module =
      LoadLibraryExW(engine.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
  if (module == nullptr) {
    core::Log("guest: cannot load %ls (error %lu)", engine.c_str(),
              GetLastError());
    return false;
  }
  const auto find = [module](auto& function, const char* name) {
    function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(
        GetProcAddress(module, name));
    return function != nullptr;
  };
  if (!find(exports_.init, "MultiverseEngine_Init") ||
      !find(exports_.step, "MultiverseEngine_Step") ||
      !find(exports_.is_ready, "MultiverseEngine_IsReady") ||
      !find(exports_.shutdown, "MultiverseEngine_Shutdown")) {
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
  D3DSURFACE_DESC desc = {};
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
         SUCCEEDED(device_->CreateStateBlock(D3DSBT_ALL, &host_state_));
}

void GuestWorld::ReleaseResources() {
  if (host_state_ != nullptr) {
    host_state_->Release();
  }
  if (depth_ != nullptr) {
    depth_->Release();
  }
  if (target_ != nullptr) {
    target_->Release();
  }
  host_state_ = nullptr;
  depth_ = nullptr;
  target_ = nullptr;
}

bool GuestWorld::Start(const GuestPaths& paths, HWND window,
                       IDirect3DDevice9* device) {
  if (running_) {
    return true;
  }
  device_ = device;
  if (!LoadEngine(paths.engine) || !CreateResources()) {
    core::Log("guest: could not set up %ls", paths.engine.c_str());
    ReleaseResources();
    return false;
  }
  const std::string game_dir = paths.game_dir.string();
  const std::string log = paths.log.string();
  multiverse::InitParams params = {};
  params.api_version = multiverse::kEngineApiVersion;
  params.window = window;
  params.device = device_;
  params.game_dir = game_dir.c_str();
  params.log_path = log.c_str();
  params.target = target_;
  params.depth = depth_;
  params.width = width_;
  params.height = height_;
  {
    const ScopedHostState host(device_, host_state_);
    running_ = Guarded([&] {
      return exports_.init(&params);
    });
  }
  core::Log("guest: %ls %s", paths.engine.c_str(),
            running_ ? "started" : "failed to start");
  if (!running_) {
    ReleaseResources();
  }
  return running_;
}

void GuestWorld::Step(float dt_seconds,
                      const multiverse::CameraOverride& camera,
                      float audio_gain) {
  if (!running_) {
    return;
  }
  multiverse::StepParams params = {};
  params.dt_seconds = dt_seconds;
  params.target = target_;
  params.depth = depth_;
  params.camera = &camera;
  params.audio_gain = audio_gain;
  const ScopedHostState host(device_, host_state_);
  if (!Guarded([&] {
        return exports_.step(&params);
      })) {
    // Its state is unknown after a fault, so it is never called again.
    running_ = false;
    core::Log("guest: step failed; portal closed");
  }
}

bool GuestWorld::IsReady(multiverse::PlayerState* player) const {
  return running_ && exports_.is_ready(player);
}

void GuestWorld::Stop() {
  if (running_) {
    const ScopedHostState host(device_, host_state_);
    Guarded([&] {
      exports_.shutdown();
      return true;
    });
    running_ = false;
  }
  ReleaseResources();
}

}  // namespace multiverse::portal
