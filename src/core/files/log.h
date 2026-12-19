// Minimal append-only text log shared by every multiverse plugin.

#ifndef GTA_MULTIVERSE_SRC_CORE_FILES_LOG_H_
#define GTA_MULTIVERSE_SRC_CORE_FILES_LOG_H_

#include <filesystem>

namespace multiverse::core {

// Starts a fresh log at `path`. Later calls to Log() append to it.
void InitLog(const std::filesystem::path& path);

// Appends to the log at `path` another module started.
void AppendLog(const std::filesystem::path& path);

// printf-style line writer; adds a timestamp and a trailing newline.
void Log(const char* format, ...);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_FILES_LOG_H_
