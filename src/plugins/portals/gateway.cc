#include "plugins/portals/gateway.h"

#include <d3d9.h>
#include <windows.h>

#include <cmath>
#include <memory>
#include <numbers>
#include <optional>

#include "core/log.h"
#include "core/memory.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"
#include "sa/addresses.h"
#include "sa/camera.h"
#include "sa/frame_events.h"
#include "sa/host_input.h"
#include "sa/player.h"
#include "sa/scene_events.h"

namespace multiverse::portals {
namespace {

using portal::Vector3;

constexpr int kGameStateInGame = 9;
// Frames CJ must have stayed put before the doorways appear, so that happens
// after the start-up moves.
constexpr int kSettleFrames = 720;
// Moving farther than this in one frame is a teleport.
constexpr float kTeleportDistance = 5.0f;

// The middle of the row: the road at the end of Grove Street, travelling east.
constexpr Vector3 kRowCentre = {2501.0f, -1668.0f, 12.4f};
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

struct World {
  portal::GuestPaths paths;
  portal::GuestWorld guest;
  std::optional<portal::Portal> door;
  Vector3 guest_player = {};  // While the player is inside.
  bool is_visible = false;
};

struct State {
  std::vector<std::unique_ptr<World>> worlds;
  World* inside = nullptr;
  portal::Portal inside_door;  // Valid while `inside` is set.
  Vector3 host_player = {};
  LARGE_INTEGER last_tick = {};
  int settled_frames = 0;
  bool has_booted = false;  // Tried once; a failed or faulted guest stays off.
};

State& GetState() {
  static State state;
  return state;
}

IDirect3DDevice9* Device() {
  return *core::FromAddress<IDirect3DDevice9**>(sa::address::kD3D9Device);
}

HWND GameWindow() {
  D3DDEVICE_CREATION_PARAMETERS creation = {.DeviceType = D3DDEVTYPE_HAL};
  Device()->GetCreationParameters(&creation);
  return creation.hFocusWindow;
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

Vector3 HostPlayer() {
  const sa::Vector3 position = sa::PlayerPosition();
  return {position.x, position.y, position.z};
}

// The point `metres` past an anchor (behind it when negative), at body height.
Vector3 Beyond(const portal::Anchor& anchor, float metres) {
  const Vector3 forward = portal::Facing(anchor.heading);
  return {anchor.floor.x + forward.x * metres,
          anchor.floor.y + forward.y * metres, anchor.floor.z + kBodyHeight};
}

multiverse::PlayerState Pose(const Vector3& position, float heading) {
  return {{position.x, position.y, position.z}, heading};
}

std::optional<portal::View> HostView() {
  const auto camera = sa::ActiveCamera();
  if (!camera) {
    return std::nullopt;
  }
  return portal::View{
      {camera->position.x, camera->position.y, camera->position.z},
      {camera->forward.x, camera->forward.y, camera->forward.z},
      {camera->up.x, camera->up.y, camera->up.z},
      camera->tan_half_vertical_fov};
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

void Boot(State& state) {
  state.has_booted = true;
  HWND window = GameWindow();
  for (const auto& world : state.worlds) {
    world->guest.Start(world->paths, window, Device());
  }
  const Vector3 spot = Beyond({kRowCentre, kRowHeading}, -kViewingDistance);
  if (sa::TeleportPlayer({spot.x, spot.y, spot.z})) {
    sa::TurnPlayer(kRowHeading);
  }
}

// The doorway for a guest that is ready to say where its player stands.
portal::Portal MakeDoor(const State& state, std::size_t index,
                        const multiverse::PlayerState& ready) {
  portal::Portal door;
  door.host = RowAnchor(index, state.worlds.size());
  door.guest = portal::DoorwayAhead(ready, kWaitingBefore, kBodyHeight);
  core::Log("portal %zu open at %.1f %.1f %.1f", index, door.host.floor.x,
            door.host.floor.y, door.host.floor.z);
  return door;
}

void Enter(State& state, World& world, const portal::Portal& door) {
  const portal::Anchor& guest = door.guest;
  state.inside_door = door;
  world.guest_player = Beyond(guest, kArrivalBeyond);
  world.guest.PlacePlayer(Pose(world.guest_player, guest.heading));
  state.inside = &world;
  sa::FreezePlayer(true);
  core::Log("player entered %ls", world.paths.engine.filename().c_str());
}

// Puts CJ back before the doorway, facing away from it.
void Leave(State& state) {
  World& world = *state.inside;
  const portal::Anchor& guest = state.inside_door.guest;
  world.guest.PlacePlayer(Pose(Beyond(guest, -kWaitingBefore), guest.heading));
  const Vector3 back = Beyond(state.inside_door.host, -kReturnBefore);
  sa::FreezePlayer(false);
  if (sa::TeleportPlayer({back.x, back.y, back.z})) {
    sa::TurnPlayer(state.inside_door.host.heading + std::numbers::pi_v<float>);
  }
  state.host_player = back;
  state.inside = nullptr;
  core::Log("player left %ls", world.paths.engine.filename().c_str());
}

// One frame with the player in a guest world: their input drives it, and
// walking back through its doorway returns them.
void PlayInside(State& state, float seconds) {
  World& world = *state.inside;
  sa::FreezePlayer(true);  // Scripts may hand control back.
  const multiverse::InputFrame input = sa::ReadInput(GameWindow());
  world.guest.Step(seconds, {}, 1.0f, &input);
  if (!world.guest.IsRunning()) {
    Leave(state);
    return;
  }
  multiverse::PlayerState player = {};
  if (!world.guest.IsReady(&player)) {
    return;  // A cutscene.
  }
  const Vector3 now = {player.position[0], player.position[1],
                       player.position[2]};
  portal::Anchor way_back = state.inside_door.guest;
  way_back.heading += std::numbers::pi_v<float>;
  if (portal::Crossed(way_back, state.inside_door.width, world.guest_player,
                      now)) {
    Leave(state);
    return;
  }
  world.guest_player = now;
}

// One frame on Grove Street: each doorway in sight shows its world.
void PlayOutside(State& state, float seconds) {
  const Vector3 before = state.host_player;
  state.host_player = HostPlayer();
  const bool has_jumped =
      std::hypot(state.host_player.x - before.x,
                 state.host_player.y - before.y) > kTeleportDistance;
  state.settled_frames = has_jumped ? 0 : state.settled_frames + 1;
  if (!state.has_booted) {
    const bool is_settled_now = state.settled_frames >= kSettleFrames;
    if (is_settled_now) {
      Boot(state);
    }
    return;
  }
  const auto view = HostView();
  for (std::size_t i_world = 0; i_world < state.worlds.size(); ++i_world) {
    World& world = *state.worlds[i_world];
    if (!world.guest.IsRunning()) {
      continue;
    }
    multiverse::PlayerState player = {};
    if (!world.guest.IsReady(&player)) {
      world.guest.Step(seconds, {}, 0.0f);  // Still playing its intro.
      continue;
    }
    if (!world.door) {
      world.door = MakeDoor(state, i_world, player);
    }
    const portal::Portal door = *world.door;
    const bool has_walked_through =
        !has_jumped &&
        portal::Crossed(door.host, door.width, before, state.host_player);
    if (has_walked_through) {
      Enter(state, world, door);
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

// Runs between frames.
void OnFrame() {
  State& state = GetState();
  const float seconds = SecondsSinceLastFrame(state);
  for (const auto& world : state.worlds) {
    world->is_visible = false;
  }
  const bool is_outside_game =
      Device() == nullptr || *core::FromAddress<const int*>(
                                 sa::address::kGameState) != kGameStateInGame;
  if (is_outside_game) {
    return;
  }
  if (state.inside) {
    PlayInside(state, seconds);
  } else {
    PlayOutside(state, seconds);
  }
}

void AfterWorld() {
  for (const auto& world : GetState().worlds) {
    const bool is_door_shown = world->is_visible && world->door;
    if (is_door_shown) {
      portal::DrawPortal(Device(), *world->door, world->guest.Target());
    }
  }
}

void AfterHud() {
  const World* inside = GetState().inside;
  if (inside) {
    portal::DrawFullScreen(Device(), inside->guest.Target());
  }
}

}  // namespace

bool OpenGateway(const std::vector<portal::GuestPaths>& guests) {
  State& state = GetState();
  for (const portal::GuestPaths& paths : guests) {
    auto world = std::make_unique<World>();
    world->paths = paths;
    state.worlds.push_back(std::move(world));
  }
  const bool has_frame_hook = sa::RunEveryFrame(&OnFrame);
  const bool has_scene_hook = sa::RunAfterWorldRender(&AfterWorld);
  const bool has_hud_hook = sa::RunAfterHud(&AfterHud);
  return has_frame_hook && has_scene_hook && has_hud_hook;
}

}  // namespace multiverse::portals
