// Walking the top-level windows for the one to capture.
#include "capture/target.h"

#include <windows.h>

#include <bit>
#include <filesystem>
#include <optional>
#include <string>

#include "bridge/shared_region.h"

namespace capture {
namespace {

struct Search {
  const Query* query = nullptr;
  std::optional<Target> best;
  LONG best_area = 0;
};

bool IsExecutable(DWORD process_id, const std::wstring& name) {
  const bridge::UniqueHandle process(
      OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id));
  wchar_t path[MAX_PATH] = {};
  DWORD length = MAX_PATH;
  const bool is_known =
      process &&
      QueryFullProcessImageNameW(process.get(), 0, path, &length) != FALSE;
  if (!is_known) {
    return false;
  }

  const std::wstring file = std::filesystem::path(path).filename().wstring();
  return _wcsicmp(file.c_str(), name.c_str()) == 0;
}

BOOL CALLBACK Consider(HWND window, LPARAM parameter) {
  Search& search = *std::bit_cast<Search*>(parameter);
  DWORD process_id = 0;
  GetWindowThreadProcessId(window, &process_id);
  RECT client{};
  const bool is_shown = IsWindowVisible(window) != FALSE &&
                        IsIconic(window) == FALSE &&
                        GetClientRect(window, &client) != FALSE;
  const LONG area = client.right * client.bottom;
  const bool is_larger = is_shown && area > search.best_area;
  if (!is_larger) {
    return TRUE;
  }

  const Query& query = *search.query;
  const bool is_match = query.process_id != 0
                            ? process_id == query.process_id
                            : IsExecutable(process_id, query.executable);
  if (is_match) {
    search.best = Target{.window = window, .process_id = process_id};
    search.best_area = area;
  }

  return TRUE;
}

}  // namespace

std::optional<Target> FindTarget(const Query& query) {
  Search search{.query = &query, .best = std::nullopt};
  Search* const state = &search;
  EnumWindows(Consider, std::bit_cast<LPARAM>(state));
  return search.best;
}

}  // namespace capture
