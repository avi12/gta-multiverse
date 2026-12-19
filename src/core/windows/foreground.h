// Handing the keyboard from one game to the other. Windows allows it only to
// the process that is in front.
#ifndef GTA_MULTIVERSE_SRC_CORE_WINDOWS_FOREGROUND_H_
#define GTA_MULTIVERSE_SRC_CORE_WINDOWS_FOREGROUND_H_

#include <windows.h>

#include <span>
#include <string_view>

namespace multiverse::core {

// The process of the window in front, or 0.
DWORD ForegroundProcess();

// Restores and focuses the process's main window. False, and logged, if that
// cannot be done.
bool BringProcessToFront(DWORD process_id);

// The same for the first window of a program with one of these file names.
bool BringProgramToFront(std::span<const std::wstring_view> names);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_WINDOWS_FOREGROUND_H_
