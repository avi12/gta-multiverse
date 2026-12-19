// multiverse_portals.asi: the loader for doorways on Grove Street into the other games, each
// running live inside San Andreas. Walk through one to play that game, and
// back through the same spot to return.
//
// scripts\multiverse_portals.ini, one section per game, each optional:
//   [ViceCity] and [GTA3]
//   GameDir=<that game's install folder>

#include <windows.h>

#include <filesystem>
#include <iterator>
#include <vector>

#include "core/files/log.h"
#include "core/files/paths.h"
#include "core/memory/memory.h"
#include "plugins/portals/host.h"

namespace multiverse::portals {
namespace {

constexpr wchar_t kLogFile[] = L"multiverse_portals.log";
constexpr wchar_t kIniFile[] = L"multiverse_portals.ini";
constexpr wchar_t kGameplay[] = L"multiverse\\multiverse_gameplay.dll";

struct Game {
  const wchar_t* section;
  const wchar_t* engine;
  const wchar_t* log;
};

// Left to right as the doorways stand.
constexpr Game kGames[] = {
    {L"ViceCity", L"multiverse\\multiverse_reVC.dll",
     L"multiverse_vice_city.log"},
    {L"GTA3", L"multiverse\\multiverse_re3.dll", L"multiverse_gta3.log"},
};

void Install() {
  const auto plugins = core::PluginDirectory();
  core::InitLog(plugins / kLogFile);
  const auto ini = plugins / kIniFile;
  std::vector<portal::GuestPaths> guests;
  for (const Game& game : kGames) {
    wchar_t game_directory[MAX_PATH] = {};
    GetPrivateProfileStringW(game.section, L"GameDir", L"", game_directory,
                             static_cast<DWORD>(std::size(game_directory)),
                             ini.c_str());
    const bool has_game_directory = game_directory[0] != L'\0';
    if (has_game_directory) {
      guests.push_back(
          {plugins / game.engine, game_directory, plugins / game.log});
    }
  }
  if (guests.empty()) {
    core::Log("portals off: no GameDir in %ls", ini.c_str());
    return;
  }
  core::Log("portals installed: %zu games, hooked=%d", guests.size(),
            static_cast<int>(
                StartHost(guests, plugins / kGameplay, plugins / kLogFile)));
}

}  // namespace
}  // namespace multiverse::portals

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  if (is_attaching) {
    DisableThreadLibraryCalls(module);
    multiverse::portals::Install();
  }
  return TRUE;
}
