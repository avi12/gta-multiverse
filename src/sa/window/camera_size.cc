// Wraps the game's calls to CameraSize.

#include "sa/window/camera_size.h"

#include <array>
#include <cstddef>
#include <utility>

#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

struct Rect {
  int x, y, width, height;
};

using CameraSizeFn = void(__cdecl*)(void* camera, const Rect* rect,
                                    float view_window, float aspect);

// RwCamera::frameBuffer, and RwRaster::width.
constexpr std::size_t kCameraRasterOffset = 0x60;
constexpr std::size_t kRasterWidthOffset = 0xC;

Rect fallback = {};
std::array<core::Address, address::kCameraSizeCalls.size()> originals = {};

template <std::size_t Site>
void __cdecl SizeCamera(void* camera, const Rect* rect, float view_window,
                        float aspect) {
  const bool is_measured = camera && !rect;
  if (is_measured) {
    const auto raster = *core::FromAddress<core::Address*>(
        core::AddressOf(camera) + kCameraRasterOffset);
    const bool is_unsized =
        *core::FromAddress<int*>(raster + kRasterWidthOffset) == 0;
    if (is_unsized) {
      rect = &fallback;
    }
  }
  core::FromAddress<CameraSizeFn>(originals[Site])(camera, rect, view_window,
                                                   aspect);
}

template <std::size_t... Site>
void Redirect(std::index_sequence<Site...>) {
  (core::RedirectCall(
       "camera size", address::kCameraSizeCalls[Site],
       core::FromAddress<const void*>(core::AddressOf(&SizeCamera<Site>)),
       &originals[Site]),
   ...);
}

}  // namespace

void KeepCameraSized(int width, int height) {
  fallback = {.x = 0, .y = 0, .width = width, .height = height};
  static bool is_hooked = false;
  if (!is_hooked) {
    Redirect(std::make_index_sequence<address::kCameraSizeCalls.size()>{});
    is_hooked = true;
  }
}

}  // namespace multiverse::sa
