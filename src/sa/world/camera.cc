// Reads and overrides the game's RenderWare camera.

#include "sa/world/camera.h"

#include <cstdint>

#include "core/memory/memory.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

// RenderWare layouts: CCamera::m_pRwCamera (sdk CCamera.h), RwCamera's parent
// frame and view window, and the world matrix inside RwFrame (rwcore.h).
constexpr std::uintptr_t kRwCameraInCamera = 0x954;
constexpr std::uintptr_t kFrameInRwCamera = 0x4;
constexpr std::uintptr_t kViewWindowHeightInRwCamera = 0x6C;
constexpr std::uintptr_t kUpInFrame = 0x60;
constexpr std::uintptr_t kAtInFrame = 0x70;
constexpr std::uintptr_t kPositionInFrame = 0x80;

template <typename Value>
Value Read(std::uintptr_t address) {
  return *core::FromAddress<const Value*>(address);
}

// eSwitchType::JUMPCUT and the script's claim on the camera.
constexpr short kJumpCut = 2;
constexpr int kScriptControl = 1;

using SetFixedPositionFn = void(__thiscall*)(void*, const core::Vector3*,
                                             const core::Vector3*);
using TakeControlFn = void(__thiscall*)(void*, const core::Vector3*, short,
                                        int);
using RestoreFn = void(__thiscall*)(void*);
using SetNearClipFn = void(__thiscall*)(void*, float);

}  // namespace

void HoldCamera(const core::Vector3& position, const core::Vector3& target,
                float near_clip) {
  auto* const camera = core::FromAddress<void*>(address::kTheCamera);
  const core::Vector3 upright = {};
  core::FromAddress<SetFixedPositionFn>(address::kCameraSetFixedPosition)(
      camera, &position, &upright);
  core::FromAddress<TakeControlFn>(address::kCameraTakeControl)(
      camera, &target, kJumpCut, kScriptControl);
  core::FromAddress<SetNearClipFn>(address::kCameraSetNearClip)(camera,
                                                                near_clip);
}

void ReleaseCamera() {
  core::FromAddress<RestoreFn>(address::kCameraRestore)(
      core::FromAddress<void*>(address::kTheCamera));
}

std::optional<core::View> ActiveCamera() {
  const auto camera =
      Read<std::uintptr_t>(address::kTheCamera + kRwCameraInCamera);
  const bool is_camera_missing = camera == 0;
  if (is_camera_missing) {
    return std::nullopt;
  }
  const auto frame = Read<std::uintptr_t>(camera + kFrameInRwCamera);
  const bool is_frame_missing = frame == 0;
  if (is_frame_missing) {
    return std::nullopt;
  }
  return core::View{Read<core::Vector3>(frame + kPositionInFrame),
                    Read<core::Vector3>(frame + kAtInFrame),
                    Read<core::Vector3>(frame + kUpInFrame),
                    Read<float>(camera + kViewWindowHeightInRwCamera)};
}

}  // namespace multiverse::sa
