// Finding the window to capture, by process id or executable name.
#ifndef CAPTURE_TARGET_H_
#define CAPTURE_TARGET_H_

#include <windows.h>

#include <optional>
#include <string>

namespace capture {

struct Query {
  // 0 matches by executable name instead.
  DWORD process_id = 0;
  std::wstring executable = L"GTA5_Enhanced.exe";
};

struct Target {
  HWND window = nullptr;
  DWORD process_id = 0;
};

// The largest visible top-level window that matches.
std::optional<Target> FindTarget(const Query& query);

}  // namespace capture

#endif  // CAPTURE_TARGET_H_
