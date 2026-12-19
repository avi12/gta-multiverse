// The player's stay in Los Santos: put at the doorway on arrival, shown it,
// and watched until they walk back. Script thread only.
#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_VISIT_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_VISIT_H_

#include <windows.h>

#include "portal/portal_math.h"

namespace multiverse::gta5 {

class Visit {
 public:
  // Teleports the player, waiting (in game frames) for the ground to load.
  // The scripted camera must be released first.
  void Arrive(float heading);

  // Call every frame while active: draws the doorway. True when the player
  // walks back through it. Ends quietly if the host is back in front.
  bool Update(DWORD host_process);

  [[nodiscard]] bool IsActive() const {
    return is_active_;
  }

 private:
  portal::Anchor doorway_ = {};
  portal::Vector3 last_position_ = {};
  bool is_active_ = false;
  bool has_been_in_front_ = false;
  bool is_hotkey_held_ = false;

  // F7: stands the doorway back ahead of the player, as in San Andreas.
  void PlaceDoorwayOnHotkey(DWORD front);
};

}  // namespace multiverse::gta5

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_VISIT_VISIT_H_
