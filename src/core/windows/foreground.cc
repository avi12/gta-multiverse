// Finding a game's window and focusing it.
#include "core/windows/foreground.h"

#include <windows.h>

#include <array>
#include <bit>
#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>

#include "core/files/log.h"

namespace multiverse::core {
namespace {

using Predicate = std::function<bool(DWORD)>;

DWORD ProcessOf(HWND window) {
  DWORD process_id = 0;
  GetWindowThreadProcessId(window, &process_id);
  return process_id;
}

// The first visible, unowned top-level window of a wanted process.
HWND MainWindow(const Predicate& is_wanted) {
  HWND window = FindWindowExW(nullptr, nullptr, nullptr, nullptr);
  bool is_left = window != nullptr;
  while (is_left) {
    const bool is_main = IsWindowVisible(window) != FALSE &&
                         GetWindow(window, GW_OWNER) == nullptr;
    const bool is_found = is_main && is_wanted(ProcessOf(window));
    if (is_found) {
      break;
    }

    window = FindWindowExW(nullptr, window, nullptr, nullptr);
    is_left = window != nullptr;
  }

  return window;
}

bool BringToFront(const Predicate& is_wanted) {
  auto* const found = MainWindow(is_wanted);
  const bool is_missing = found == nullptr;
  if (is_missing) {
    Log("foreground: no window to focus");
    return false;
  }

  const bool is_minimised = IsIconic(found) != FALSE;
  if (is_minimised) {
    ShowWindow(found, SW_RESTORE);
  }

  const bool is_focused = SetForegroundWindow(found) != FALSE;
  if (!is_focused) {
    Log("foreground: Windows refused the focus");
  }

  return is_focused;
}

bool IsProgram(DWORD process_id, std::span<const std::wstring_view> names) {
  auto* const process =
      OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
  const bool is_closed_to_us = process == nullptr;
  if (is_closed_to_us) {
    return false;
  }

  std::array<wchar_t, MAX_PATH> path = {};
  auto length = static_cast<DWORD>(path.size());
  const bool is_read =
      QueryFullProcessImageNameW(process, 0, path.data(), &length) != FALSE;
  CloseHandle(process);
  if (!is_read) {
    return false;
  }

  const std::wstring file_name =
      std::filesystem::path(path.data()).filename().wstring();
  bool is_named = false;
  for (const std::wstring_view name : names) {
    const bool is_same =
        CompareStringOrdinal(file_name.data(),
                             static_cast<int>(file_name.size()), name.data(),
                             static_cast<int>(name.size()), TRUE) == CSTR_EQUAL;
    is_named = is_named || is_same;
  }

  return is_named;
}

}  // namespace

DWORD ForegroundProcess() {
  auto* const window = GetForegroundWindow();
  return window == nullptr ? 0 : ProcessOf(window);
}

bool BringProcessToFront(DWORD process_id) {
  return BringToFront([process_id](DWORD other) {
    return other == process_id;
  });
}

bool BringProgramToFront(std::span<const std::wstring_view> names) {
  return BringToFront([names](DWORD process_id) {
    return IsProgram(process_id, names);
  });
}

}  // namespace multiverse::core
