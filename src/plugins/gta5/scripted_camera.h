// The GTA V side of being driven: one scripted camera, the world streamed
// around it, no HUD, and everything given back on release. Script thread only.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCRIPTED_CAMERA_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCRIPTED_CAMERA_H_

#include "plugins/gta5/camera_math.h"

namespace multiverse::gta5 {

class ScriptedCamera {
 public:
  // Call every frame while driven: the HUD and focus last one frame.
  void Drive(const CameraShot& shot);
  // Does nothing when not driving.
  void Release();

 private:
  int camera_ = 0;
  int player_ = 0;
  bridge::Vector3 home_ = {};  // Where the player was before.
};

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_SCRIPTED_CAMERA_H_
