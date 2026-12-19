// multiverse_gta5.asi: the GTA V plugin's entry. It logs the build and where
// the player stands, and while the host publishes poses on the frame bridge it
// drives a scripted camera from them; F8 turns that off and on. Story mode
// only; Script Hook V closes the game online.

#include <windows.h>

#include <array>
#include <atomic>
#include <filesystem>
#include <optional>
#include <string>

#include "bridge/protocol.h"
#include "core/files/log.h"
#include "main.h"
#include "natives.h"
#include "plugins/gta5/camera_math.h"
#include "plugins/gta5/pose_feed.h"
#include "plugins/gta5/scripted_camera.h"

namespace {

constexpr ULONGLONG kReportMilliseconds = 5000;
constexpr wchar_t kLog[] = L"multiverse_gta5.log";

HMODULE g_module = nullptr;
std::atomic<bool> g_is_enabled = true;

void OnKey(DWORD key, WORD /*repeats*/, BYTE /*scan_code*/, BOOL /*extended*/,
           BOOL /*alt*/, BOOL was_down, BOOL is_up) {
  const bool is_press = key == VK_F8 && was_down == FALSE && is_up == FALSE;
  if (is_press) {
    g_is_enabled = !g_is_enabled;
    multiverse::core::Log("gta5: F8, driving %s", g_is_enabled ? "on" : "off");
  }
}

void LogPlayer() {
  const Ped ped = PLAYER::PLAYER_PED_ID();
  const Vector3 at = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
  multiverse::core::Log("gta5: player at %.2f %.2f %.2f", at.x, at.y, at.z);
}

void Run() {
  std::array<wchar_t, MAX_PATH> plugin = {};
  GetModuleFileNameW(g_module, plugin.data(),
                     static_cast<DWORD>(plugin.size()));
  multiverse::core::InitLog(std::filesystem::path(plugin.data()).parent_path() /
                            kLog);
  multiverse::core::Log("gta5: running, game version %d",
                        static_cast<int>(getGameVersion()));
  multiverse::gta5::PoseFeed feed;
  std::string error;
  const bool is_bridged = feed.Open(error);
  if (!is_bridged) {
    multiverse::core::Log("gta5: no bridge: %s", error.c_str());
  }

  multiverse::gta5::ScriptedCamera camera;
  ULONGLONG reported_ms = 0;
  while (true) {
    const ULONGLONG now_ms = GetTickCount64();
    const bool is_report_due = now_ms - reported_ms >= kReportMilliseconds;
    if (is_report_due) {
      LogPlayer();
      reported_ms = now_ms;
    }

    const std::optional<bridge::Pose> pose = feed.Poll(now_ms);
    const std::optional<multiverse::gta5::CameraShot> shot =
        pose && g_is_enabled ? multiverse::gta5::ShotOf(*pose) : std::nullopt;
    if (shot) {
      camera.Drive(*shot);
    } else {
      camera.Release();
    }

    WAIT(0);
  }
}

}  // namespace

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID /*reserved*/) {
  const bool is_attaching = reason == DLL_PROCESS_ATTACH;
  const bool is_detaching = reason == DLL_PROCESS_DETACH;
  if (is_attaching) {
    g_module = module;
    scriptRegister(module, &Run);
    keyboardHandlerRegister(&OnKey);
  } else if (is_detaching) {
    keyboardHandlerUnregister(&OnKey);
    scriptUnregister(module);
  }
  return TRUE;
}
