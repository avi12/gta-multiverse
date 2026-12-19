// multiverse_gta5.asi: the first GTA V plugin. It only shows that Script Hook V
// runs our code on this game build: it logs the build and where the player
// stands, beside the game. Story mode only; Script Hook V closes the game
// online.

#include <windows.h>

#include <array>
#include <filesystem>

#include "core/files/log.h"
#include "main.h"
#include "natives.h"

namespace {

constexpr DWORD kReportMilliseconds = 5000;
constexpr wchar_t kLog[] = L"multiverse_gta5.log";

HMODULE g_module = nullptr;

void Report() {
  std::array<wchar_t, MAX_PATH> plugin = {};
  GetModuleFileNameW(g_module, plugin.data(),
                     static_cast<DWORD>(plugin.size()));
  multiverse::core::InitLog(std::filesystem::path(plugin.data()).parent_path() /
                            kLog);
  multiverse::core::Log("gta5: running, game version %d",
                        static_cast<int>(getGameVersion()));
  while (true) {
    const Ped ped = PLAYER::PLAYER_PED_ID();
    const Vector3 at = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
    multiverse::core::Log("gta5: player at %.2f %.2f %.2f", at.x, at.y, at.z);
    WAIT(kReportMilliseconds);
  }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  const bool is_detaching = reason == DLL_PROCESS_DETACH;
  if (is_attaching) {
    g_module = module;
    scriptRegister(module, &Report);
  } else if (is_detaching) {
    scriptUnregister(module);
  }
  return TRUE;
}
