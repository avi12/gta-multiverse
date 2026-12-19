// multiverse_gta5.asi: the GTA V plugin's entry. It logs the build and where
// the player stands, and while the host publishes poses on the frame bridge it
// drives a scripted camera from them. When the host's player walks through its
// doorway, the GTA V player takes over until they walk back. F8 turns that off and on. Story mode
// only; Script Hook V closes the game online.

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "core/files/log.h"
#include "core/windows/foreground.h"
#include "main.h"
#include "natives.h"
#include "plugins/gta5/camera_math.h"
#include "plugins/gta5/pose_feed.h"
#include "plugins/gta5/scripted_camera.h"
#include "plugins/gta5/visit/visit.h"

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
  multiverse::gta5::Visit visit;
  const std::optional<bridge::Pose> leftover = feed.Latest();
  bridge::CrossingWatch entries(leftover ? leftover->crossings : 0);
  std::uint32_t returns = 0;
  ULONGLONG reported_ms = 0;
  while (true) {
    const ULONGLONG now_ms = GetTickCount64();
    const bool is_report_due = now_ms - reported_ms >= kReportMilliseconds;
    if (is_report_due) {
      LogPlayer();
      reported_ms = now_ms;
    }

    const std::optional<bridge::Pose> pose = feed.Poll(now_ms);
    const std::optional<bridge::Pose> latest = feed.Latest();
    const bool has_entered = latest && entries.Take(latest->crossings);
    const bool is_arriving = has_entered && g_is_enabled;
    if (is_arriving) {
      camera.Release();
      feed.Report(0, returns);
      visit.Arrive(latest->player_heading);
    }

    const bool is_driving = pose && g_is_enabled && !visit.IsActive();
    const std::optional<multiverse::gta5::CameraShot> shot =
        is_driving ? multiverse::gta5::ShotOf(*pose) : std::nullopt;
    if (shot) {
      camera.Drive(*shot);
    } else {
      camera.Release();
    }

    const bool has_walked_back =
        visit.IsActive() && visit.Update(feed.HostProcess());
    if (has_walked_back) {
      ++returns;
    }

    feed.Report(shot ? pose->frame_id : 0, returns);
    // After the report that says so is out.
    if (has_walked_back) {
      multiverse::core::BringProcessToFront(feed.HostProcess());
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
