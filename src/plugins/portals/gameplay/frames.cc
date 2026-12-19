// What each frame does: in San Andreas the guests draw its doorways; inside a
// guest, the other worlds draw that guest's doorways.

#include "plugins/portals/gameplay/frames.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <span>
#include <string_view>

#include "core/keys.h"
#include "core/memory/memory.h"
#include "core/windows/foreground.h"
#include "plugins/portals/gameplay/places.h"
#include "plugins/portals/gameplay/swap/engines.h"
#include "plugins/portals/gameplay/travel.h"
#include "portal/portal_math.h"
#include "portal/portal_renderer.h"
#include "sa/addresses.h"
#include "sa/input/host_input.h"
#include "sa/world/camera.h"
#include "sa/world/player.h"

namespace multiverse::portals {
namespace {

using portal::Vector3;

// Frames CJ must have stayed put before the doorways appear, so that happens
// after the start-up moves.
constexpr int kSettleFrames = 720;
// Moving farther than this in one frame is a teleport.
constexpr float kTeleportDistance = 5.0f;
// San Andreas' row at start-up: in the yard beside CJ's house, walking east.
constexpr Vector3 kStartCentre = {2503.0f, -1683.0f, 12.4f};
constexpr float kStartHeading = -std::numbers::pi_v<float> / 2.0f;
constexpr float kViewingDistance = 9.0f;
// How far above the doorway's floor San Andreas' camera is kept: the ground
// beside its doorway can stand higher than the guest's.
constexpr float kLowestHostEye = 0.5f;
// Beyond this a guest is paused and its doorway not drawn.
constexpr float kActiveDistance = 80.0f;
// Stands the current world's doorways in front of the player.
constexpr int kPlaceHotkey = VK_F7;
constexpr float kPlaceAhead = 4.0f;
// How loud the guest the player is in plays. Test runs happen unattended.
#ifdef MULTIVERSE_TEST_HARNESS
constexpr float kInsideGain = 0.0f;
#else
constexpr float kInsideGain = 1.0f;
#endif

void Boot(Session& session) {
  session.has_booted = true;
  for (const auto& world : session.worlds) {
    StartGuest(*world, GameWindow(), Device());
  }
  // A swapped-in DLL keeps the rows, and leaves the player where they stand.
  if (session.hubs[kHostPlace].is_placed) {
    return;
  }
  PlaceHub(session, kHostPlace, kStartCentre, kStartHeading, 0.0f);
  const portal::Anchor row = session.hubs[kHostPlace].centre;
  if (sa::TeleportPlayer(Beyond(row, -kViewingDistance))) {
    sa::TurnPlayer(kStartHeading);
  }
}

// Keeps guests that are still playing their intros going, and stands the first
// row of each as it becomes ready: just ahead of where its player starts.
void WakeGuests(Session& session, float seconds) {
  for (std::size_t i_place = 1; i_place < PlaceCount(session); ++i_place) {
    World* const world = GuestAt(session, i_place);
    const bool is_skipped = i_place == session.inside || world == nullptr;
    if (is_skipped) {
      continue;
    }
    multiverse::PlayerState player = {};
    if (!world->guest.IsReady(&player)) {
      world->guest.Step(seconds, {}, 0.0f);
      continue;
    }
    if (!session.hubs[i_place].is_placed) {
      const Vector3 feet = {player.position[0], player.position[1],
                            player.position[2] - kBodyHeight};
      PlaceHub(session, i_place, feet,
               player.heading + std::numbers::pi_v<float>, -kWaitingBefore);
    }
  }
}

// True once per press of the hotkey, while the game has the keyboard.
bool IsHotkeyPressed(Session& session) {
  const bool is_focused = GetForegroundWindow() == GameWindow();
  const bool is_down =
      is_focused && core::IsKeyHeld(GetAsyncKeyState(kPlaceHotkey));
  const bool is_new_press = is_down && !session.is_hotkey_held;
  session.is_hotkey_held = is_down;
  return is_new_press;
}

// Stands the row ahead of a player at `position` looking along `look`.
void PlaceAhead(Session& session, const Vector3& position,
                const Vector3& look) {
  PlaceHub(session, session.inside,
           {position.x, position.y, position.z - kBodyHeight},
           portal::HeadingOf(look), kPlaceAhead);
}

// Whether the doorway is worth drawing for someone at `view`.
bool IsSeen(const portal::Portal& link, const core::View& view) {
  return portal::IsInFront(link, view) &&
         portal::Distance(link, view) <= kActiveDistance;
}

// CJ and the camera on them, as they are this frame.
multiverse::PlayerState HostPlayer(const core::View& view) {
  multiverse::PlayerState player =
      Pose(sa::PlayerPosition(), sa::PlayerHeading());
  player.gait = sa::PlayerGait();
  core::Store(view.position, player.camera_position);
  core::Store(view.forward, player.camera_forward);
  core::Store(view.up, player.camera_up);
  player.camera_tan_half_vertical_fov = view.tan_half_vertical_fov;
  return player;
}

// The programs the bridge's peer world runs as.
constexpr std::array<std::wstring_view, 2> kPeerPrograms = {
    L"GTA5_Enhanced.exe", L"GTA5.exe"};

// Stands the bridge's doorway while its peer is there.
void ShowBridge(Session& session, const core::View& view) {
  const bool is_wanted =
      session.hubs[kHostPlace].is_placed && session.bridge.Connect();
  if (is_wanted) {
    session.bridge.Update(Device(), BridgeAnchor(session), view,
                          sa::PlayerPosition(), sa::PlayerHeading());
  }
}

void PlayInHost(Session& session, float seconds) {
  const Vector3 before = session.last_position;
  const Vector3 position = sa::PlayerPosition();
  session.last_position = position;
  const float moved = std::hypot(position.x - before.x, position.y - before.y);
  const bool has_jumped = moved > kTeleportDistance;
  session.settled_frames = has_jumped ? 0 : session.settled_frames + 1;
  if (!session.has_booted) {
    const bool is_settled_now = session.settled_frames >= kSettleFrames ||
                                session.hubs[kHostPlace].is_placed;
    if (is_settled_now) {
      Boot(session);
    }
    return;
  }
  if (HasRebuiltEngine(session)) {
    RestartRebuiltEngines(session, GameWindow(), Device());
  }
  WakeGuests(session, seconds);
  if (HasReturned(session)) {
    return;
  }
  if (session.bridge.HasComeBack()) {
    ReturnFromBridge(session);
    return;
  }
  const auto view = sa::ActiveCamera();
  if (!view) {
    return;
  }
  if (IsHotkeyPressed(session)) {
    PlaceAhead(session, position, view->forward);
  }
  const bool has_entered_bridge =
      !has_jumped && session.bridge.Enter(before, position);
  ShowBridge(session, *view);
  // After the pose that says so is out: San Andreas pauses once unfocused.
  if (has_entered_bridge) {
    core::BringProgramToFront(kPeerPrograms);
  }
  for (std::size_t i_place = 1; i_place < PlaceCount(session); ++i_place) {
    const bool is_shut =
        !IsOpen(session, i_place) || !session.hubs[kHostPlace].is_placed;
    if (is_shut) {
      continue;
    }
    const portal::Portal link = Link(session, kHostPlace, i_place);
    const bool has_walked_through =
        !has_jumped && portal::Crossed(link.host, link.width, before, position);
    if (has_walked_through) {
      Travel(session, i_place, HostPlayer(*view));
      return;
    }
    if (IsSeen(link, *view)) {
      World& world = *GuestAt(session, i_place);
      world.guest.Step(seconds, portal::GuestCamera(link, *view), 0.0f);
      session.hubs[i_place].is_shown = world.guest.IsRunning();
      session.hubs[i_place].view = *view;
    }
  }
}

// The camera a guest draws with, whichever of its cameras that is.
core::View ViewOf(const multiverse::PlayerState& player) {
  return {core::Load(player.camera_position), core::Load(player.camera_forward),
          core::Load(player.camera_up), player.camera_tan_half_vertical_fov};
}

// Where `camera`, at the host end of `link`, stands as seen from its far end.
core::View SeenFrom(const portal::Portal& link, const core::View& camera) {
  return portal::ViewOf(portal::GuestCamera(link, camera),
                        camera.tan_half_vertical_fov);
}

// Fills the picture of each doorway the player of `current` can see.
void DrawOtherWorlds(Session& session, World& current, float seconds,
                     const core::View& view) {
  for (std::size_t i_place = 0; i_place < PlaceCount(session); ++i_place) {
    const bool is_here = i_place == session.inside;
    const bool is_skipped = is_here || !IsOpen(session, i_place);
    if (is_skipped) {
      continue;
    }
    const portal::Portal link = Link(session, session.inside, i_place);
    if (!IsSeen(link, view)) {
      continue;
    }
    const multiverse::CameraOverride camera = portal::GuestCamera(link, view);
    if (World* other = GuestAt(session, i_place)) {
      other->guest.Step(seconds, camera, 0.0f);
      current.guest.CapturePicture(DoorSlot(session.inside, i_place),
                                   other->guest.Target(), view);
      continue;
    }
    // Asked for where the player's camera is, not where it might be next: a
    // guess shakes the doorway, and the picture is projected from wherever San
    // Andreas really drew it.
    core::View aimed = portal::ViewOf(camera, view.tan_half_vertical_fov);
    aimed.position.z =
        std::max(aimed.position.z, link.guest.floor.z + kLowestHostEye);
    // What stands before the doorway would otherwise show inside it.
    sa::HoldCamera(aimed.position, core::Add(aimed.position, aimed.forward),
                   camera.near_clip);
    session.hubs[kHostPlace].is_shown = true;
  }
}

// Takes the player of a guest through the doorway they walked into, if any.
bool HasLeftGuest(Session& session, const multiverse::PlayerState& player,
                  const Vector3& before) {
  for (std::size_t i_place = 0; i_place < PlaceCount(session); ++i_place) {
    const bool is_here = i_place == session.inside;
    const bool is_skipped = is_here || !IsOpen(session, i_place);
    if (is_skipped) {
      continue;
    }
    const bool has_walked_through =
        portal::Crossed(DoorAnchor(session, session.inside, i_place),
                        portal::kDoorwayWidth, before, PositionOf(player));
    if (has_walked_through) {
      Travel(session, i_place, player);
      return true;
    }
  }
  return false;
}

void PlayInGuest(Session& session, World& current, float seconds) {
  sa::FreezePlayer(true);       // Scripts may hand control back.
  sa::SetPlayerVisible(false);  // Or CJ shows in the doorway back.
  // A rebuilt engine restarts from San Andreas, so go there for it.
  if (HasRebuiltEngine(session)) {
    multiverse::PlayerState player = {};
    const bool is_placed = current.guest.IsReady(&player);
    const std::size_t place = session.inside;
    Abandon(session);
    if (is_placed) {
      session.resume = Resume{place, player};
    }
    session.last_engine_check = 0;  // Restart on the next frame.
    return;
  }
  std::array<portal::Anchor, multiverse::kMaxDoors> doors = {};
  std::size_t door_count = 0;
  for (std::size_t i_place = 0; i_place < PlaceCount(session); ++i_place) {
    const bool is_elsewhere = i_place != session.inside;
    if (is_elsewhere) {
      doors[DoorSlot(session.inside, i_place)] =
          DoorAnchor(session, session.inside, i_place);
      ++door_count;
    }
  }
  // One restarted by a swap still has its intro to play through.
  WakeGuests(session, seconds);
  const multiverse::InputFrame input = sa::ReadInput(GameWindow());
  current.guest.Step(seconds, {}, kInsideGain, &input,
                     std::span(doors).first(door_count));
  if (!current.guest.IsRunning()) {
    Abandon(session);
    return;
  }
  multiverse::PlayerState player = {};
  if (!current.guest.IsReady(&player)) {
    return;  // A cutscene.
  }
  const Vector3 before = session.last_position;
  const Vector3 position = PositionOf(player);
  session.last_position = position;
  const core::View view = ViewOf(player);
  if (IsHotkeyPressed(session)) {
    PlaceAhead(session, position, view.forward);
    return;
  }
  if (!HasLeftGuest(session, player, before)) {
    DrawOtherWorlds(session, current, seconds, view);
  }
}

}  // namespace

IDirect3DDevice9* Device() {
  return *core::FromAddress<IDirect3DDevice9**>(sa::address::kD3D9Device);
}

HWND GameWindow() {
  D3DDEVICE_CREATION_PARAMETERS creation = {.DeviceType = D3DDEVTYPE_HAL};
  Device()->GetCreationParameters(&creation);
  return creation.hFocusWindow;
}

void Play(Session& session, float seconds) {
  for (Hub& hub : session.hubs) {
    hub.is_shown = false;
  }
  session.bridge.Hide();
  SettleFloors(session);
  if (World* current = GuestAt(session, session.inside)) {
    PlayInGuest(session, *current, seconds);
  } else {
    PlayInHost(session, seconds);
  }
}

void DrawInHostWorld(Session& session) {
  if (World* current = GuestAt(session, session.inside)) {
    const auto camera = sa::ActiveCamera();
    const bool is_wanted = session.hubs[kHostPlace].is_shown && camera;
    if (is_wanted) {
      current->guest.CaptureRenderTarget(
          DoorSlot(session.inside, kHostPlace),
          SeenFrom(Link(session, kHostPlace, session.inside), *camera));
    }
    return;
  }
  // Read while drawing: the camera read for the game's logic trails the one on
  // screen by a frame, which slid the pictures whenever it swung.
  if (const auto camera = sa::ActiveCamera()) {
    session.bridge.Draw(Device(), camera->position);
  }
  for (std::size_t i_place = 1; i_place < PlaceCount(session); ++i_place) {
    if (session.hubs[i_place].is_shown) {
      portal::DrawPortal(Device(), Link(session, kHostPlace, i_place),
                         {GuestAt(session, i_place)->guest.Target(),
                          session.hubs[i_place].view},
                         session.hubs[i_place].view.position);
    }
  }
}

void DrawOverHost(Session& session) {
  if (const World* current = GuestAt(session, session.inside)) {
    portal::DrawFullScreen(Device(), current->guest.Target());
  }
}

}  // namespace multiverse::portals
