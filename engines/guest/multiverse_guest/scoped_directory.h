// Copyright 2026 gta-multiverse authors.
//
// Makes the game folder the current directory for one guest call. The guest
// and the host run on the same thread, one after the other, so the original
// directory is always back before the host continues.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_SCOPED_DIRECTORY_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_SCOPED_DIRECTORY_H_

#include <windows.h>

namespace multiverse_guest {

class ScopedDirectory {
 public:
  explicit ScopedDirectory(const char* directory) {
    should_restore_ = GetCurrentDirectoryA(MAX_PATH, previous_) != 0 &&
                      SetCurrentDirectoryA(directory) != 0;
  }
  ~ScopedDirectory() {
    if (should_restore_) {
      SetCurrentDirectoryA(previous_);
    }
  }
  ScopedDirectory(const ScopedDirectory&) = delete;
  ScopedDirectory& operator=(const ScopedDirectory&) = delete;

 private:
  char previous_[MAX_PATH];
  bool should_restore_;
};

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_SCOPED_DIRECTORY_H_
