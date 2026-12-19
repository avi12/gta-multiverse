// Keeps saves and gta_sa.set inside the game copy instead of the
// "Documents\GTA San Andreas User Files" folder other installs share.

#ifndef GTA_MULTIVERSE_SRC_SA_BOOT_USER_FILES_H_
#define GTA_MULTIVERSE_SRC_SA_BOOT_USER_FILES_H_

#include <filesystem>

namespace multiverse::sa {

// Must run before WinMain. Redirects the game's user files folder to
// `folder` (created on demand). Returns false if the hook was skipped.
bool InstallUserFilesRedirect(const std::filesystem::path& folder);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_BOOT_USER_FILES_H_
