#include "portal/guest_world.h"

#include <algorithm>
#include <string>

#include "core/files/fault.h"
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
    // Guests never set this and need it smooth; San Andreas can leave it flat,
    // which turns their sky's gradient into two flat triangles.
    device_->SetRenderState(D3DRS_SHADEMODE, D3DSHADE_GOURAUD);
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

// Logs where a guest crashed, then lets the handler run.
int ReportFault(const EXCEPTION_POINTERS* fault) {
  core::LogFault(*fault->ExceptionRecord);
  return EXCEPTION_EXECUTE_HANDLER;
}

// Runs a guest call, turning a crash inside it into `false`. Kept free of
// objects with destructors, which SEH frames cannot unwind.
template <typename Call>
bool Guarded(Call call) {
  __try {
    return call();
  } __except (ReportFault(GetExceptionInformation())) {
    return false;
  }
}

}  // namespace

bool GuestWorld::LoadEngine(const std::filesystem::path& engine) {
  const auto copy = core::ShadowCopy(engine);
  module_ = copy.empty() ? nullptr
                         : LoadLibraryExW(copy.c_str(), nullptr,
                                          LOAD_WITH_ALTERED_SEARCH_PATH);
  if (!module_) {
    core::Log("guest: cannot load %ls (error %lu)", engine.c_str(),
              GetLastError());
    return false;
  }
  const auto find = [this](const char* name, auto& function) {
    return core::FindExport(module_, name, function);
  };
  const bool is_missing_exports =
      !find("MultiverseEngineInit", exports_.init) ||
      !find("MultiverseEngineStep", exports_.step) ||
      !find("MultiverseEngineIsReady", exports_.is_ready) ||
      !find("MultiverseEnginePlacePlayer", exports_.place_player) ||
      !find("MultiverseEngineGroundHeight", exports_.ground_height) ||
      !find("MultiverseEngineOnLostDevice", exports_.on_lost_device) ||
      !find("MultiverseEngineOnResetDevice", exports_.on_reset_device) ||
      !find("MultiverseEngineShutdown", exports_.shutdown);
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
         std::ranges::all_of(
             pictures_,
             [this](IDirect3DTexture9*& picture) {
               return SUCCEEDED(device_->CreateTexture(
                   width_, height_, 1, D3DUSAGE_RENDERTARGET, D3DFMT_X8R8G8B8,
                   D3DPOOL_DEFAULT, &picture, nullptr));
             }) &&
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
  for (IDirect3DTexture9*& picture : pictures_) {
    if (picture) {
      picture->Release();
    }
    picture = nullptr;
  }
  picture_views_ = {};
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
                      std::span<const Anchor> doors) {
  const bool is_stopped = !is_running_ || target_ == nullptr;
  if (is_stopped) {
    return;
  }
  multiverse::StepParams step = {};
  step.dt_seconds = dt_seconds;
  step.target = target_;
  step.depth = depth_;
  step.camera = &camera;
  step.input = input;
  step.audio_gain = audio_gain;
  std::array<multiverse::ExitDoor, multiverse::kMaxDoors> ways = {};
  const std::size_t door_count = std::min(doors.size(), ways.size());
  for (std::size_t i_door = 0; i_door < door_count; ++i_door) {
    const std::optional<View>& view = picture_views_[i_door];
    if (!view) {
      continue;
    }
    const Anchor& anchor = doors[i_door];
    multiverse::ExitDoor& way = ways[step.door_count++];
    core::Store(anchor.floor, way.floor);
    way.heading = anchor.heading;
    way.width = kDoorwayWidth;
    way.height = kDoorwayHeight;
    way.picture = pictures_[i_door];
    core::Store(view->position, way.picture_position);
    core::Store(view->forward, way.picture_forward);
    core::Store(view->up, way.picture_up);
    way.picture_tan_half_vertical_fov = view->tan_half_vertical_fov;
  }
  step.doors = ways.data();
  const ScopedHostState host(device_, host_state_);
  if (!Guarded([&] {
        return exports_.step(&step);
      })) {
    // Its state is unknown after a fault, so it is never called again.
    is_running_ = false;
    core::Log("guest: step failed; portal closed");
  }
}

void GuestWorld::CaptureRenderTarget(std::size_t slot, const View& view) {
  IDirect3DSurface9* shown = nullptr;
  const bool has_target =
      is_running_ && SUCCEEDED(device_->GetRenderTarget(0, &shown));
  if (has_target) {
    CopyPicture(slot, shown, view);
    shown->Release();
  }
}

void GuestWorld::CapturePicture(std::size_t slot, IDirect3DTexture9* frame,
                                const View& view) {
  IDirect3DSurface9* shown = nullptr;
  const bool has_frame = is_running_ && frame != nullptr &&
                         SUCCEEDED(frame->GetSurfaceLevel(0, &shown));
  if (has_frame) {
    CopyPicture(slot, shown, view);
    shown->Release();
  }
}

void GuestWorld::CopyPicture(std::size_t slot, IDirect3DSurface9* source,
                             const View& view) {
  IDirect3DSurface9* picture = nullptr;
  const bool has_surface =
      slot < pictures_.size() && pictures_[slot] != nullptr &&
      SUCCEEDED(pictures_[slot]->GetSurfaceLevel(0, &picture));
  if (has_surface) {
    const bool is_copied = SUCCEEDED(
        device_->StretchRect(source, nullptr, picture, nullptr, D3DTEXF_NONE));
    picture_views_[slot] = is_copied ? std::optional(view) : std::nullopt;
    picture->Release();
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

std::optional<float> GuestWorld::GroundHeight(const Vector3& point) {
  if (!is_running_) {
    return std::nullopt;
  }
  const ScopedHostState host(device_, host_state_);
  std::array<float, 3> from = {};
  core::Store(point, from.data());
  float height = 0.0f;
  const bool is_found = Guarded([&] {
    return exports_.ground_height(from.data(), &height);
  });
  return is_found ? std::optional(height) : std::nullopt;
}

GuestWorld::Live GuestWorld::Detach() {
  const Live live = {exports_,  module_,     device_, target_, depth_,
                     pictures_, host_state_, width_,  height_, is_running_};
  module_ = nullptr;
  target_ = nullptr;
  depth_ = nullptr;
  pictures_ = {};
  picture_views_ = {};
  host_state_ = nullptr;
  is_running_ = false;
  return live;
}

void GuestWorld::Adopt(const Live& live) {
  exports_ = live.exports;
  module_ = live.module;
  device_ = live.device;
  target_ = live.target;
  depth_ = live.depth;
  pictures_ = live.pictures;
  host_state_ = live.host_state;
  width_ = live.width;
  height_ = live.height;
  is_running_ = live.is_running;
}

bool GuestWorld::IsReady(multiverse::PlayerState* player) const {
  return is_running_ && exports_.is_ready(player);
}

void GuestWorld::LoseDevice() {
  const bool is_holding = target_ != nullptr;
  if (!is_holding) {
    return;
  }
  if (is_running_) {
    const ScopedHostState host(device_, host_state_);
    is_running_ = Guarded([&] {
      exports_.on_lost_device();
      return true;
    });
  }
  ReleaseResources();
}

void GuestWorld::RestoreDevice() {
  const bool is_waiting = is_running_ && target_ == nullptr;
  if (!is_waiting) {
    return;
  }
  if (!CreateResources()) {
    ReleaseResources();  // Tried again on the next frame.
    return;
  }
  const ScopedHostState host(device_, host_state_);
  is_running_ = Guarded([&] {
    exports_.on_reset_device(target_, depth_, width_, height_);
    return true;
  });
  core::Log("guest: %s after a device reset",
            is_running_ ? "restored" : "failed to restore");
}

void GuestWorld::Stop() {
  if (is_running_) {
    const ScopedHostState host(device_, host_state_);
    Guarded([&] {
      exports_.shutdown();
      return true;
    });
    is_running_ = false;
    // The DLL stays loaded: unloading an engine hangs on its threads. The
    // next Start loads a fresh copy beside it.
    module_ = nullptr;
  }
  ReleaseResources();
}

}  // namespace multiverse::portal
