// Writes captured frames to disk.

#ifndef GTA_MULTIVERSE_SRC_CORE_FILES_BITMAP_H_
#define GTA_MULTIVERSE_SRC_CORE_FILES_BITMAP_H_

#include <windows.h>

#include <filesystem>

namespace multiverse::core {

// A locked 32-bit (X8R8G8B8 or A8R8G8B8) surface, rows from the top.
struct Pixels {
  const void* bits;
  int pitch;
  UINT width;
  UINT height;
};

// Writes `pixels` as a 32-bit BMP. Returns whether the whole file was written.
bool WriteBitmap(const std::filesystem::path& path, const Pixels& pixels);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_FILES_BITMAP_H_
