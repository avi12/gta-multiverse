// The fixed half of the portals: it holds the game hooks and nothing else worth
// changing, and swaps in the gameplay DLL whenever it is rebuilt.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_HOST_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_HOST_H_

#include <filesystem>
#include <vector>

#include "portal/guest_world.h"

namespace multiverse::portals {

// Opens one doorway per entry of `guests`, in order from left to right, using
// the gameplay DLL at `gameplay`. Must be called once, from DllMain. Returns
// false if a game hook failed.
bool StartHost(const std::vector<portal::GuestPaths>& guests,
               const std::filesystem::path& gameplay,
               const std::filesystem::path& log);

}  // namespace multiverse::portals

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_HOST_H_
