#include "sa/camera.h"

#include <cstdint>

#include "core/memory.h"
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

}  // namespace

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
