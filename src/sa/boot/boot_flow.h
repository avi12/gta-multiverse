// Boots past the logo/intro movies and the main menu straight into a new
// game.

#ifndef GTA_MULTIVERSE_SRC_SA_BOOT_BOOT_FLOW_H_
#define GTA_MULTIVERSE_SRC_SA_BOOT_BOOT_FLOW_H_

namespace multiverse::sa {

// Must run before WinMain (i.e. from DllMain). Each returns false if a
// patch was skipped.
bool SkipMovies();
// Without the menu, the front end falls through to starting a new game.
bool SkipMainMenu();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_BOOT_BOOT_FLOW_H_
