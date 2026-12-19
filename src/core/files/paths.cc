// Resolves the game and plugin folders from the process image.

#include "core/files/paths.h"

#include <windows.h>

#include <array>

namespace multiverse::core {

std::filesystem::path GameDirectory() {
  std::array<wchar_t, MAX_PATH> buffer{};
  const DWORD length = GetModuleFileNameW(nullptr, buffer.data(),
                                          static_cast<DWORD>(buffer.size()));
  return std::filesystem::path(std::wstring(buffer.data(), length))
      .parent_path();
}

std::filesystem::path PluginDirectory() {
  return GameDirectory() / "scripts";
}

}  // namespace multiverse::core
