// What each frame does: in San Andreas the guests draw its doorways; inside a
// guest, the other worlds draw that guest's doorways.

#include "plugins/portals/gameplay/frames.h"

#include <array>
#include <cmath>
#include <numbers>
#include <span>

#include "core/memory/memory.h"
#include "plugins/portals/gameplay/engines.h"
#include "plugins/portals/gameplay/places.h"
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
// Beyond this a guest is paused and its doorway not drawn.
constexpr float kActiveDistance = 80.0f;
// Stands the current world's doorways in front of the player.
constexpr int kPlaceHotkey = VK_F7;
constexpr float kPlaceAhead = 4.0f;
constexpr SHORT kKeyHeld = static_cast<SHORT>(0x8000);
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
    World& world = *GuestAt(session, i_place);
    multiverse::PlayerState player = {};
    if (!world.guest.IsReady(&player)) {
      world.guest.Step(seconds, {}, 0.0f);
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
      is_focused && (GetAsyncKeyState(kPlaceHotkey) & kKeyHeld) != 0;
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
  player.camera_position[0] = view.position.x;
  player.camera_position[1] = view.position.y;
  player.camera_position[2] = view.position.z;
  player.camera_forward[0] = view.forward.x;
  player.camera_forward[1] = view.forward.y;
  player.camera_forward[2] = view.forward.z;
  return player;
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
  const auto view = sa::ActiveCamera();
  if (!view) {
    return;
  }
  session.view_tan = view->tan_half_vertical_fov;
  if (IsHotkeyPressed(session)) {
    PlaceAhead(session, position, view->forward);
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

// The camera following a guest's player, taken to have San Andreas' lens.
core::View ViewOf(const Session& session,
                  const multiverse::PlayerState& player) {
  const Vector3 forward = {player.camera_forward[0], player.camera_forward[1],
                           player.camera_forward[2]};
  const float level = std::hypot(forward.x, forward.y);
  const bool is_vertical = level <= 0.0f;
  const Vector3 upward = is_vertical
                             ? Vector3{0.0f, 0.0f, 1.0f}
                             : Vector3{-forward.z * forward.x / level,
                                       -forward.z * forward.y / level, level};
  return {{player.camera_position[0], player.camera_position[1],
           player.camera_position[2]},
          forward,
          upward,
          session.view_tan};
}

// Where `camera`, at the host end of `link`, stands as seen from its far end.
core::View SeenFrom(const portal::Portal& link, const core::View& camera) {
  const multiverse::CameraOverride mapped = portal::GuestCamera(link, camera);
  return {{mapped.position[0], mapped.position[1], mapped.position[2]},
          {mapped.forward[0], mapped.forward[1], mapped.forward[2]},
          {mapped.up[0], mapped.up[1], mapped.up[2]},
          camera.tan_half_vertical_fov};
}

// Fills the picture of each doorway the player of `current` can see.
void DrawOtherWorlds(Session& session, World& current, float seconds,
                     const core::View& view, const core::View& before) {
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
    // San Andreas draws after this, and its picture is shown a frame later
    // still, so its camera is aimed where the player's will be by then.
    const multiverse::CameraOverride ahead = portal::GuestCamera(
        link, portal::Ahead(before, view,
                            static_cast<float>(session.picture_lag.Frames())));
    const Vector3 eye = {ahead.position[0], ahead.position[1],
                         ahead.position[2]};
    session.picture_lag.Requested(
        {eye,
         {ahead.forward[0], ahead.forward[1], ahead.forward[2]},
         {ahead.up[0], ahead.up[1], ahead.up[2]},
         view.tan_half_vertical_fov});
    // What stands before the doorway would otherwise show inside it.
    sa::HoldCamera(eye,
                   {eye.x + ahead.forward[0], eye.y + ahead.forward[1],
                    eye.z + ahead.forward[2]},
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
  const core::View view = ViewOf(session, player);
  const core::View before_view = session.last_guest_view.value_or(view);
  session.last_guest_view = view;
  if (IsHotkeyPressed(session)) {
    PlaceAhead(session, position, view.forward);
    return;
  }
  if (!HasLeftGuest(session, player, before)) {
    DrawOtherWorlds(session, current, seconds, view, before_view);
  }
}

}  // namespace

static_assert(kKeptRows == kMaxPlaces);

void KeepRows(const Session& session, KeptRows& kept) {
  for (std::size_t i = 0; i < kKeptRows; ++i) {
    const Hub& hub = session.hubs[i];
    const portal::Anchor& centre = hub.centre;
    kept.rows[i] = {{centre.floor.x, centre.floor.y, centre.floor.z},
                    centre.heading,
                    hub.is_placed};
  }
}

void RestoreRows(Session& session, const KeptRows& kept) {
  for (std::size_t i = 0; i < kKeptRows; ++i) {
    const KeptRows::Row& row = kept.rows[i];
    session.hubs[i].centre = {{row.floor[0], row.floor[1], row.floor[2]},
                              row.heading};
    session.hubs[i].is_placed = row.is_placed;
  }
}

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
      session.picture_lag.Drawn(*camera);
      current->guest.CaptureRenderTarget(
          DoorSlot(session.inside, kHostPlace),
          SeenFrom(Link(session, kHostPlace, session.inside), *camera));
    }
    return;
  }
  for (std::size_t i_place = 1; i_place < PlaceCount(session); ++i_place) {
    if (session.hubs[i_place].is_shown) {
      portal::DrawPortal(Device(), Link(session, kHostPlace, i_place),
                         {GuestAt(session, i_place)->guest.Target(),
                          session.hubs[i_place].view});
    }
  }
}

void DrawOverHost(Session& session) {
  if (const World* current = GuestAt(session, session.inside)) {
    portal::DrawFullScreen(Device(), current->guest.Target());
  }
}

}  // namespace multiverse::portals
