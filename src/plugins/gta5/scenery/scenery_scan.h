// Measures the street around the doorway's Los Santos spot with rays, a few
// each frame, and publishes each finished grid for the host.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCENERY_SCENERY_SCAN_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCENERY_SCENERY_SCAN_H_

#include "bridge/scenery/scenery.h"

namespace multiverse::gta5 {

class SceneryScan {
 public:
  // Each frame the camera is at the doorway, so its surroundings are loaded.
  void Step();

 private:
  bridge::SceneryMapping mapping_;
  int next_point_ = 0;
};

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCENERY_SCENERY_SCAN_H_
