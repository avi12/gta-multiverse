// The plugin's log, multiverse_remix.log beside the game.
#include "log.h"

#include <windows.h>

#include <array>
#include <fstream>
#include <mutex>

namespace classics {

const std::filesystem::path& GameFolder() {
  static const std::filesystem::path kFolder = [] {
    std::array<wchar_t, MAX_PATH> path{};
    GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    return std::filesystem::path(path.data()).parent_path();
  }();
  return kFolder;
}

void Log(std::string_view message) {
  static std::mutex mutex;
  const std::scoped_lock lock(mutex);
  std::ofstream file(GameFolder() / "multiverse_remix.log", std::ios::app);
  file << message << '\n';
}

}  // namespace classics
