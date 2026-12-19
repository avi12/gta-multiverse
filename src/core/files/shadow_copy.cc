// Makes numbered copies of a DLL to load and removes stale ones.

#include "core/files/shadow_copy.h"

#include <windows.h>

#include <string>
#include <system_error>

namespace multiverse::core {
namespace {

// More reloads than one session will see.
constexpr int kMaxCopies = 1000;

}  // namespace

std::uint64_t WriteTime(const std::filesystem::path& file) {
  WIN32_FILE_ATTRIBUTE_DATA data = {};
  const bool is_unreadable =
      GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &data) == FALSE;
  if (is_unreadable) {
    return 0;
  }
  return ULARGE_INTEGER{
      {data.ftLastWriteTime.dwLowDateTime, data.ftLastWriteTime.dwHighDateTime}}
      .QuadPart;
}

std::filesystem::path ShadowCopy(const std::filesystem::path& library) {
  const std::wstring prefix = library.stem().wstring() + L".live";
  std::error_code error;
  for (const auto& entry :
       std::filesystem::directory_iterator(library.parent_path(), error)) {
    if (entry.path().filename().wstring().starts_with(prefix)) {
      // Fails, harmlessly, for a copy that is still loaded.
      std::error_code in_use;
      std::filesystem::remove(entry.path(), in_use);
    }
  }
  for (int i = 0; i < kMaxCopies; ++i) {
    std::filesystem::path copy = library;
    copy.replace_filename(prefix + std::to_wstring(i) + L".dll");
    const bool is_copied =
        CopyFileW(library.c_str(), copy.c_str(), TRUE) != FALSE;
    if (is_copied) {
      return copy;
    }
  }
  return {};
}

}  // namespace multiverse::core
