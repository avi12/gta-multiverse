// multiverse_portals.asi: a doorway in front of CJ on Grove Street that shows
// Vice City (or GTA III), running live inside San Andreas.
//
// scripts\multiverse_portals.ini:
//   [Portal]
//   GameDir=<that game's install folder>   (required)
//   Engine=<guest DLL>                     (default
//   multiverse\multiverse_reVC.dll)

#include <d3d9.h>
#include <windows.h>

#include <filesystem>
#include <iterator>
#include <optional>
#include <string>

#include "core/log.h"
#include "core/paths.h"
#include "portal/guest_world.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"
#include "sa/addresses.h"
#include "sa/camera.h"
#include "sa/frame_events.h"
#include "sa/player.h"
#include "sa/scene_events.h"

namespace multiverse::portals {
namespace {

constexpr wchar_t kLogFile[] = L"multiverse_portals.log";
constexpr wchar_t kIniFile[] = L"multiverse_portals.ini";
constexpr wchar_t kGuestLogFile[] = L"multiverse_guest.log";
constexpr wchar_t kDefaultEngine[] = L"multiverse\\multiverse_reVC.dll";

constexpr int kGameStateInGame = 9;
// Frames the player must have existed for, so the guest loads only once the
// start-up teleport and fade are over.
constexpr int kSettleFrames = 300;
constexpr float kDoorwayAheadHost = 6.0f;
constexpr float kDoorwayAheadGuest = 2.0f;
constexpr float kPedCentreHeight = 1.0f;
// Beyond this the guest is paused and the doorway not drawn.
constexpr float kActiveDistance = 80.0f;
constexpr float kMaxStepSeconds = 0.1f;

struct State {
  portal::GuestPaths paths;
  portal::GuestWorld guest;
  std::optional<portal::Portal> door;
  portal::Anchor host_anchor = {};
  LARGE_INTEGER last_tick = {};
  int frames_in_game = 0;
  bool start_failed = false;
  bool visible = false;
};

State& GetState() {
  static State state;
  return state;
}

IDirect3DDevice9* Device() {
  return *reinterpret_cast<IDirect3DDevice9**>(sa::address::kD3D9Device);
}

float SecondsSinceLastFrame(State& state) {
  LARGE_INTEGER now = {};
  LARGE_INTEGER frequency = {};
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  const float seconds =
      static_cast<float>(now.QuadPart - state.last_tick.QuadPart) /
      static_cast<float>(frequency.QuadPart);
  state.last_tick = now;
  return seconds < kMaxStepSeconds ? seconds : kMaxStepSeconds;
}

portal::Vector3 ToPortal(const sa::Vector3& v) { return {v.x, v.y, v.z}; }

std::optional<portal::View> HostView() {
  const auto camera = sa::ActiveCamera();
  if (!camera) return std::nullopt;
  return portal::View{ToPortal(camera->position), ToPortal(camera->forward),
                      ToPortal(camera->up), camera->tan_half_vertical_fov};
}

// Boots the guest and places the doorway in front of the player.
void Start(State& state) {
  const sa::Vector3 player = sa::PlayerPosition();
  multiverse::PlayerState here = {{player.x, player.y, player.z},
                                  sa::PlayerHeading()};
  state.host_anchor =
      portal::DoorwayAhead(here, kDoorwayAheadHost, kPedCentreHeight);
  D3DDEVICE_CREATION_PARAMETERS creation = {};
  Device()->GetCreationParameters(&creation);
  state.start_failed =
      !state.guest.Start(state.paths, creation.hFocusWindow, Device());
}

// Runs between frames: loads the guest, then advances it for this camera.
void OnFrame() {
  State& state = GetState();
  const float seconds = SecondsSinceLastFrame(state);
  state.visible = false;
  if (state.start_failed || Device() == nullptr) return;
  if (*reinterpret_cast<const int*>(sa::address::kGameState) !=
      kGameStateInGame) {
    return;
  }
  if (!state.guest.running()) {
    if (!state.door && ++state.frames_in_game == kSettleFrames) Start(state);
    return;
  }

  multiverse::CameraOverride camera = {};
  multiverse::PlayerState player = {};
  if (!state.guest.IsReady(&player)) {
    state.guest.Step(seconds, camera, 0.0f);  // Still playing its intro.
    return;
  }
  if (!state.door) {
    portal::Portal door;
    door.host = state.host_anchor;
    door.guest =
        portal::DoorwayAhead(player, kDoorwayAheadGuest, kPedCentreHeight);
    state.door = door;
    core::Log("portal open at %.1f %.1f %.1f", door.host.floor.x,
              door.host.floor.y, door.host.floor.z);
  }
  const auto view = HostView();
  if (!view || !portal::IsInFront(*state.door, *view) ||
      portal::Distance(*state.door, *view) > kActiveDistance) {
    return;
  }
  camera = portal::GuestCamera(*state.door, *view);
  state.guest.Step(seconds, camera, 0.0f);
  state.visible = state.guest.running();
}

void AfterWorld() {
  State& state = GetState();
  if (state.visible) {
    portal::DrawPortal(Device(), *state.door, state.guest.target());
  }
}

void Install() {
  const auto plugins = core::PluginDirectory();
  core::InitLog(plugins / kLogFile);
  const auto ini = plugins / kIniFile;
  const auto read = [&ini](const wchar_t* key, const wchar_t* fallback) {
    wchar_t text[MAX_PATH] = {};
    GetPrivateProfileStringW(L"Portal", key, fallback, text,
                             static_cast<DWORD>(std::size(text)), ini.c_str());
    return std::filesystem::path(text);
  };
  State& state = GetState();
  state.paths.game_dir = read(L"GameDir", L"");
  state.paths.engine = plugins / read(L"Engine", kDefaultEngine);
  state.paths.log = plugins / kGuestLogFile;
  if (state.paths.game_dir.empty()) {
    core::Log("portals off: no [Portal] GameDir in %ls", ini.c_str());
    return;
  }
  const bool frame = sa::RunEveryFrame(&OnFrame);
  const bool scene = sa::RunAfterWorldRender(&AfterWorld);
  core::Log("portals installed: frame=%d scene=%d", frame, scene);
}

}  // namespace
}  // namespace multiverse::portals

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID /*reserved*/) {
  if (reason == DLL_PROCESS_ATTACH) {
    DisableThreadLibraryCalls(module);
    multiverse::portals::Install();
  }
  return TRUE;
}
