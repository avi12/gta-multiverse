// The swappable half of the portals: where the doorways stand, walking through
// them and drawing them. Rebuild it and the running game picks it up.

#include <d3d9.h>
#include <windows.h>

#include <cmath>
#include <numbers>
#include <optional>

#include "core/files/log.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"
#include "plugins/portals/gameplay_api.h"
#include "plugins/portals/session.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"
#include "sa/addresses.h"
#include "sa/hooks/frame_events.h"
#include "sa/hooks/scene_events.h"
#include "sa/input/escape_guard.h"
#include "sa/input/host_input.h"
#include "sa/world/camera.h"
#include "sa/world/player.h"

namespace multiverse::portals {
namespace {

using portal::Vector3;

constexpr int kGameStateInGame = 9;

constexpr int kGameSessionInGame = 9;
// Frames CJ must have stayed put before the doorways appear, so that happens
// after the start-up moves.
constexpr int kSettleFrames = 720;
// Moving farther than this in one frame is a teleport.
constexpr float kTeleportDistance = 5.0f;

// The middle of the row: the road at the end of Grove Street, travelling east.
constexpr Vector3 kRowCentre = {2503.0f, -1683.0f, 12.4f};
constexpr float kRowHeading = -std::numbers::pi_v<float> / 2.0f;
constexpr float kDoorwayGap = 0.6f;
// Where CJ is put to face the row, this far before it.
constexpr float kViewingDistance = 9.0f;
constexpr float kGroundProbeHeight = 3.0f;

constexpr float kBodyHeight = 1.0f;  // A ped's centre above its feet.
// A guest's player waits this far before its doorway, hidden by the near
// plane, and arrives this far beyond it.
constexpr float kWaitingBefore = 2.0f;
constexpr float kArrivalBeyond = 0.75f;
constexpr float kReturnBefore = 1.0f;
// Beyond this a guest is paused and its doorway not drawn.
constexpr float kActiveDistance = 80.0f;
constexpr float kMaxStepSeconds = 0.1f;
constexpr std::uint64_t kEngineCheckMilliseconds = 1000;
// Whoever walks through a doorway comes out at least this far past it, so a
// small step back or a settling body does not send them straight through again.
constexpr float kClearOfDoorway = 0.4f;
// How loud the guest the player is in plays. Test runs happen unattended.
#ifdef MULTIVERSE_TEST_HARNESS
constexpr float kInsideGain = 0.0f;
#else
constexpr float kInsideGain = 1.0f;
#endif

IDirect3DDevice9* Device() {
  return *core::FromAddress<IDirect3DDevice9**>(sa::address::kD3D9Device);
}

HWND GameWindow() {
  D3DDEVICE_CREATION_PARAMETERS creation = {.DeviceType = D3DDEVTYPE_HAL};
  Device()->GetCreationParameters(&creation);
  return creation.hFocusWindow;
}

float SecondsSinceLastFrame(Session& session) {
  LARGE_INTEGER now = {};
  LARGE_INTEGER frequency = {};
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  const float seconds =
      static_cast<float>(now.QuadPart - session.last_tick.QuadPart) /
      static_cast<float>(frequency.QuadPart);
  session.last_tick = now;
  return seconds < kMaxStepSeconds ? seconds : kMaxStepSeconds;
}

// The point `metres` past an anchor (behind it when negative), at body height.
Vector3 Beyond(const portal::Anchor& anchor, float metres) {
  const Vector3 forward = portal::Facing(anchor.heading);
  return {anchor.floor.x + forward.x * metres,
          anchor.floor.y + forward.y * metres, anchor.floor.z + kBodyHeight};
}

// Moves `player` on along `heading` until they are clear of the doorway there.
void StepClear(multiverse::PlayerState& player, const portal::Anchor& door,
               float heading) {
  const Vector3 onward = portal::Facing(heading);
  const float past = (player.position[0] - door.floor.x) * onward.x +
                     (player.position[1] - door.floor.y) * onward.y;
  const bool is_clear = past >= kClearOfDoorway;
  if (is_clear) {
    return;
  }
  player.position[0] += onward.x * (kClearOfDoorway - past);
  player.position[1] += onward.y * (kClearOfDoorway - past);
}

multiverse::PlayerState Pose(const Vector3& position, float heading) {
  return {.position = {position.x, position.y, position.z}, .heading = heading};
}

// CJ and the camera on them, as they are this frame.
multiverse::PlayerState HostPlayer(const core::View& view) {
  multiverse::PlayerState player =
      Pose(sa::PlayerPosition(), sa::PlayerHeading());
  player.gait = sa::PlayerGait();
  player.camera_position[0] = view.position.x;
  player.camera_position[1] = view.position.y;
  player.camera_position[2] = view.position.z;
  player.camera_forward[0] = view.forward.x;
  player.camera_forward[1] = view.forward.y;
  player.camera_forward[2] = view.forward.z;
  return player;
}

Vector3 PositionOf(const multiverse::PlayerState& player) {
  return {player.position[0], player.position[1], player.position[2]};
}

// The host side of doorway `index` of `count`, side by side across the road.
portal::Anchor RowAnchor(std::size_t index, std::size_t count) {
  const float spacing = portal::Portal{}.width + kDoorwayGap;
  const float right_of_centre =
      (static_cast<float>(index) - static_cast<float>(count - 1) / 2.0f) *
      spacing;
  const Vector3 forward = portal::Facing(kRowHeading);
  Vector3 floor = {kRowCentre.x + forward.y * right_of_centre,
                   kRowCentre.y - forward.x * right_of_centre, kRowCentre.z};
  const auto ground =
      sa::GroundHeight({floor.x, floor.y, floor.z + kGroundProbeHeight});
  if (ground) {
    floor.z = *ground;
  }
  return {floor, kRowHeading};
}

// Starts a guest from the engine DLL as it is now on disk.
void StartGuest(World& world, HWND window) {
  world.engine_time = core::WriteTime(world.paths.engine);
  world.door.reset();
  world.guest.Start(world.paths, window, Device());
}

// Restarts each guest whose engine was rebuilt, so engine changes reach the
// running game. Only while the player is outside: it replaces the world.
void SwapRebuiltEngines(Session& session) {
  const std::uint64_t now = GetTickCount64();
  const bool is_too_soon =
      now - session.last_engine_check < kEngineCheckMilliseconds;
  if (is_too_soon) {
    return;
  }
  session.last_engine_check = now;
  for (const auto& world : session.worlds) {
    const std::uint64_t written = core::WriteTime(world->paths.engine);
    const bool is_rebuilt = written != 0 && written != world->engine_time;
    if (is_rebuilt) {
      core::Log("swap: restarting %ls", world->paths.engine.filename().c_str());
      world->guest.Stop();
      StartGuest(*world, GameWindow());
    }
  }
}

void Boot(Session& session) {
  session.has_booted = true;
  HWND window = GameWindow();
  for (const auto& world : session.worlds) {
    StartGuest(*world, window);
  }
  const Vector3 spot = Beyond({kRowCentre, kRowHeading}, -kViewingDistance);
  if (sa::TeleportPlayer({spot.x, spot.y, spot.z})) {
    sa::TurnPlayer(kRowHeading);
  }
}

// The doorway for a guest that is ready to say where its player stands.
portal::Portal MakeDoor(const Session& session, std::size_t index,
                        const multiverse::PlayerState& ready) {
  portal::Portal door;
  door.host = RowAnchor(index, session.worlds.size());
  door.guest = portal::DoorwayAhead(ready, kWaitingBefore, kBodyHeight);
  core::Log("portal %zu open at %.1f %.1f %.1f", index, door.host.floor.x,
            door.host.floor.y, door.host.floor.z);
  return door;
}

void Enter(Session& session, World& world, const portal::Portal& door,
           const core::View& view) {
  multiverse::PlayerState arrival = portal::ToGuest(door, HostPlayer(view));
  StepClear(arrival, door.guest, door.guest.heading);
  session.inside_door = door;
  world.guest_player = PositionOf(arrival);
  world.guest.PlacePlayer(arrival);
  session.inside = &world;
  sa::FreezePlayer(true);
  sa::SetPlayerVisible(false);
  core::Log("player entered %ls", world.paths.engine.filename().c_str());
}

// Brings CJ out of the doorway as the guest's player went into it.
void Leave(Session& session, const multiverse::PlayerState& guest_player) {
  World& world = *session.inside;
  const portal::Portal& door = session.inside_door;
  multiverse::PlayerState out = portal::ToHost(door, guest_player);
  StepClear(out, door.host, door.host.heading + std::numbers::pi_v<float>);
  const portal::Anchor& guest = door.guest;
  world.guest.PlacePlayer(Pose(Beyond(guest, -kWaitingBefore), guest.heading));
  sa::FreezePlayer(false);
  sa::SetPlayerVisible(true);
  sa::ReleaseCamera();
  const Vector3 back = PositionOf(out);
  if (sa::TeleportPlayer(back)) {
    const Vector3 look = {out.camera_forward[0], out.camera_forward[1],
                          out.camera_forward[2]};
    sa::TurnPlayer(portal::HeadingOf(look));
    sa::SetPlayerHeading(out.heading);
    sa::SetPlayerGait(out.gait);
  }
  session.host_player = back;
  session.inside = nullptr;
  core::Log("player left %ls", world.paths.engine.filename().c_str());
}

// The player of a guest that has stopped: put back before the doorway.
void Abandon(Session& session) {
  const portal::Anchor& guest = session.inside_door.guest;
  Leave(session, Pose(Beyond(guest, -kReturnBefore),
                      guest.heading + std::numbers::pi_v<float>));
}

// One frame with the player in a guest world: their input drives it, and
// walking back through its doorway returns them.
void PlayInside(Session& session, float seconds) {
  World& world = *session.inside;
  sa::FreezePlayer(true);       // Scripts may hand control back.
  sa::SetPlayerVisible(false);  // Or CJ shows in the doorway back.
  const multiverse::InputFrame input = sa::ReadInput(GameWindow());
  world.guest.Step(seconds, {}, kInsideGain, &input, &session.inside_door);
  if (!world.guest.IsRunning()) {
    Abandon(session);
    return;
  }
  multiverse::PlayerState player = {};
  if (!world.guest.IsReady(&player)) {
    return;  // A cutscene.
  }
  const Vector3 now = {player.position[0], player.position[1],
                       player.position[2]};
  portal::Anchor way_back = session.inside_door.guest;
  way_back.heading += std::numbers::pi_v<float>;
  if (portal::Crossed(way_back, session.inside_door.width, world.guest_player,
                      now)) {
    Leave(session, player);
    return;
  }
  world.guest_player = now;
  // Look at San Andreas from where the guest's camera stands, for the picture
  // in the doorway back.
  const multiverse::PlayerState seen =
      portal::ToHost(session.inside_door, player);
  const Vector3 eye = {seen.camera_position[0], seen.camera_position[1],
                       seen.camera_position[2]};
  sa::HoldCamera(
      eye, {eye.x + seen.camera_forward[0], eye.y + seen.camera_forward[1],
            eye.z + seen.camera_forward[2]});
}

// One frame on Grove Street: each doorway in sight shows its world.
void PlayOutside(Session& session, float seconds) {
  const Vector3 before = session.host_player;
  session.host_player = sa::PlayerPosition();
  const bool has_jumped =
      std::hypot(session.host_player.x - before.x,
                 session.host_player.y - before.y) > kTeleportDistance;
  session.settled_frames = has_jumped ? 0 : session.settled_frames + 1;
  if (!session.has_booted) {
    const bool is_settled_now = session.settled_frames >= kSettleFrames;
    if (is_settled_now) {
      Boot(session);
    }
    return;
  }
  SwapRebuiltEngines(session);
  const auto view = sa::ActiveCamera();
  for (std::size_t i_world = 0; i_world < session.worlds.size(); ++i_world) {
    World& world = *session.worlds[i_world];
    if (!world.guest.IsRunning()) {
      continue;
    }
    multiverse::PlayerState player = {};
    if (!world.guest.IsReady(&player)) {
      world.guest.Step(seconds, {}, 0.0f);  // Still playing its intro.
      continue;
    }
    if (!world.door) {
      world.door = MakeDoor(session, i_world, player);
    }
    const portal::Portal door = *world.door;
    const bool has_walked_through =
        !has_jumped && view &&
        portal::Crossed(door.host, door.width, before, session.host_player);
    if (has_walked_through) {
      Enter(session, world, door, *view);
      return;
    }
    const bool is_door_hidden = !view || !portal::IsInFront(door, *view) ||
                                portal::Distance(door, *view) > kActiveDistance;
    if (is_door_hidden) {
      continue;
    }
    world.guest.Step(seconds, portal::GuestCamera(door, *view), 0.0f);
    world.is_visible = world.guest.IsRunning();
  }
}

}  // namespace
}  // namespace multiverse::portals

using multiverse::portals::Session;

bool MultiverseGameplayAttach(std::uint32_t version, std::size_t session_size,
                              const wchar_t* log) {
  const bool is_compatible = version == multiverse::portals::kSessionVersion &&
                             session_size == sizeof(Session);
  if (is_compatible) {
    multiverse::core::AppendLog(log);
  }
  return is_compatible;
}

void MultiverseGameplayFrame(Session* session) {
  using multiverse::portals::Device;
  using multiverse::portals::kGameStateInGame;
  const float seconds = multiverse::portals::SecondsSinceLastFrame(*session);
  for (const auto& world : session->worlds) {
    world->is_visible = false;
  }
  const bool is_outside_game =
      Device() == nullptr ||
      *multiverse::core::FromAddress<const int*>(
          multiverse::sa::address::kGameState) != kGameStateInGame;
  if (is_outside_game) {
    return;
  }
  multiverse::sa::GuardEscape(multiverse::portals::GameWindow(),
                              session->inside != nullptr);
  if (session->inside) {
    multiverse::portals::PlayInside(*session, seconds);
  } else {
    multiverse::portals::PlayOutside(*session, seconds);
  }
}

void MultiverseGameplayAfterWorld(Session* session) {
  if (session->inside) {
    session->inside->guest.CaptureExitPicture();
    return;
  }
  for (const auto& world : session->worlds) {
    const bool is_door_shown = world->is_visible && world->door;
    if (is_door_shown) {
      multiverse::portal::DrawPortal(multiverse::portals::Device(),
                                     *world->door, world->guest.Target());
    }
  }
}

void MultiverseGameplayAfterHud(Session* session) {
  if (session->inside) {
    multiverse::portal::DrawFullScreen(multiverse::portals::Device(),
                                       session->inside->guest.Target());
  }
}
