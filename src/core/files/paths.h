// Well-known folders, resolved from the running game executable.

#ifndef GTA_MULTIVERSE_SRC_CORE_FILES_PATHS_H_
#define GTA_MULTIVERSE_SRC_CORE_FILES_PATHS_H_

#include <filesystem>

namespace multiverse::core {

// Folder holding the game executable (the process image).
std::filesystem::path GameDirectory();

// The ASI loader's plugin folder. Multiverse owns only the
// `multiverse_*` entries inside it.
std::filesystem::path PluginDirectory();

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_FILES_PATHS_H_
