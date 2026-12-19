// Applies edits of the game's rtx.conf to the running renderer. Remix itself
// only reads the file at startup.
#include "live_config.h"

#include <windows.h>

#include <fstream>
#include <map>
#include <string>
#include <string_view>

#include "log.h"
#include "remix_api.h"

namespace classics {
namespace {

using Options = std::map<std::string, std::string>;

std::string Trim(std::string_view text) {
  constexpr std::string_view kBlank = " \t\r";
  const auto first = text.find_first_not_of(kBlank);
  const bool is_blank = first == std::string_view::npos;
  if (is_blank) {
    return {};
  }

  const auto last = text.find_last_not_of(kBlank);
  return std::string(text.substr(first, last - first + 1));
}

Options ReadOptions() {
  Options options;
  std::ifstream file(GameFolder() / "rtx.conf");
  std::string line;
  while (std::getline(file, line)) {
    const auto equals = line.find('=');
    const bool is_option =
        equals != std::string::npos && !line.starts_with('#');
    if (is_option) {
      const std::string_view view = line;
      options[Trim(view.substr(0, equals))] = Trim(view.substr(equals + 1));
    }
  }

  return options;
}

// Sends what differs from `applied`, keeping failures to retry on the next edit.
void ApplyChanges(Options& applied) {
  const Options options = ReadOptions();
  if (options.empty()) {
    return;
  }

  for (const auto& [key, value] : options) {
    const auto known = applied.find(key);
    const bool is_unchanged = known != applied.end() && known->second == value;
    if (is_unchanged) {
      continue;
    }

    const bool is_applied = SetRemixOption(key, value);
    if (is_applied) {
      applied[key] = value;
    }
  }

  std::erase_if(applied, [&options](const auto& entry) {
    const bool is_removed = !options.contains(entry.first);
    if (is_removed) {
      Log("live: " + entry.first + " removed; its default needs a restart");
    }
    return is_removed;
  });
}

}  // namespace

void WatchConfig() {
  // What Remix read for itself while starting.
  Options applied = ReadOptions();
  HANDLE change = FindFirstChangeNotificationW(
      GameFolder().c_str(), FALSE,
      FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME);
  const bool is_unwatchable = change == INVALID_HANDLE_VALUE;
  if (is_unwatchable) {
    Log("live: cannot watch the game folder");
    return;
  }

  // The log lives in the watched folder, so it is written only on real changes.
  Log("live: watching rtx.conf");
  while (true) {
    const bool has_changed =
        WaitForSingleObject(change, INFINITE) == WAIT_OBJECT_0;
    if (!has_changed) {
      return;
    }

    // Editors save in several writes; let the file settle first.
    constexpr DWORD kSettleMs = 200;
    Sleep(kSettleMs);
    FindNextChangeNotification(change);
    ApplyChanges(applied);
  }
}

}  // namespace classics
