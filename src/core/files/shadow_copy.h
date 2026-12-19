// Copies of DLLs to load from, so the originals stay free to be rebuilt and
// installed while the game runs.

#ifndef GTA_MULTIVERSE_SRC_CORE_FILES_SHADOW_COPY_H_
#define GTA_MULTIVERSE_SRC_CORE_FILES_SHADOW_COPY_H_

#include <filesystem>

namespace multiverse::core {

// A fresh copy of `library` beside it, named <stem>.live<n>.dll. Copies of it
// that are no longer loaded are removed. Empty if the copy failed.
std::filesystem::path ShadowCopy(const std::filesystem::path& library);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_FILES_SHADOW_COPY_H_
