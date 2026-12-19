// How many frames pass between asking the host for a picture and a guest
// showing it, measured from the cameras the host really drew with.

#ifndef GTA_MULTIVERSE_SRC_PORTAL_PICTURE_LAG_H_
#define GTA_MULTIVERSE_SRC_PORTAL_PICTURE_LAG_H_

#include <array>
#include <cstddef>

#include "core/geometry.h"

namespace multiverse::portal {

class PictureLag {
 public:
  // Notes the camera asked for this frame.
  void Requested(const core::View& view);
  // Notes the camera this frame's picture was drawn with. A still camera
  // matches every request alike, so it teaches nothing.
  void Drawn(const core::View& view);
  // Frames to aim ahead by; zero until the camera has first moved.
  [[nodiscard]] int Frames() const {
    return frames_;
  }

 private:
  static constexpr std::size_t kRemembered = 8;

  std::array<core::View, kRemembered> requests_ = {};  // Newest first.
  std::size_t count_ = 0;
  int frames_ = 0;
};

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_PICTURE_LAG_H_
