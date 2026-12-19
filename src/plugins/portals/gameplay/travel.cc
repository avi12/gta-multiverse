// Walking through: the player leaves one world and arrives in another with the
// same stride, facing and view.

#include "plugins/portals/gameplay/travel.h"

#include <numbers>

#include "core/files/log.h"
#include "plugins/portals/gameplay/places.h"
#include "portal/portal_math.h"
#include "sa/input/host_input.h"
#include "sa/world/camera.h"
#include "sa/world/player.h"

namespace multiverse::portals {
namespace {

// Whoever walks through a doorway comes out at least this far past it, so a
// small step back or a settling body does not send them straight through again.
constexpr float kClearOfDoorway = 0.4f;
constexpr float kReturnBefore = 1.0f;

// Moves `player` on until they are clear of the doorway they came out of.
void StepClear(multiverse::PlayerState& player, const portal::Anchor& door) {
  const portal::Vector3 onward = portal::Facing(door.heading);
  const float past = (player.position[0] - door.floor.x) * onward.x +
                     (player.position[1] - door.floor.y) * onward.y;
  const bool is_clear = past >= kClearOfDoorway;
  if (is_clear) {
    return;
  }
  player.position[0] += onward.x * (kClearOfDoorway - past);
  player.position[1] += onward.y * (kClearOfDoorway - past);
}

void ArriveInHost(const multiverse::PlayerState& player) {
  sa::FreezePlayer(false);
  sa::SetPlayerVisible(true);
  sa::ReleaseCamera();
  if (!sa::TeleportPlayer(PositionOf(player))) {
    return;
  }
  sa::TurnPlayer(portal::HeadingOf(core::Load(player.camera_forward)));
  sa::SetPlayerHeading(player.heading);
  sa::SetPlayerGait(player.gait);
}

}  // namespace

void Travel(Session& session, std::size_t to,
            const multiverse::PlayerState& player) {
  const std::size_t from = session.inside;
  session.resume.reset();  // Walking elsewhere overrides going back.
  const portal::Portal link = Link(session, from, to);
  multiverse::PlayerState arrival = portal::ToGuest(link, player);
  StepClear(arrival, link.guest);
  if (World* left = GuestAt(session, from)) {
    // Out of sight behind the doorway, where its picture cuts them away.
    left->guest.PlacePlayer(
        Pose(Beyond(link.host, kWaitingBefore), link.host.heading));
  } else {
    sa::FreezePlayer(true);
    sa::SetPlayerVisible(false);
  }
  if (World* entered = GuestAt(session, to)) {
    entered->guest.PlacePlayer(arrival);
  } else {
    ArriveInHost(arrival);
  }
  session.inside = to;
  session.last_position = PositionOf(arrival);
  core::Log("player went from world %zu to %zu", from, to);
}

void ReturnFromBridge(Session& session) {
  const portal::Anchor door = BridgeAnchor(session);
  const float heading = door.heading + std::numbers::pi_v<float>;
  const portal::Vector3 position = Beyond(door, -kReturnBefore);
  if (World* current = GuestAt(session, session.inside)) {
    current->guest.PlacePlayer(Pose(position, heading));
  } else {
    if (!sa::TeleportPlayer(position)) {
      core::Log("bridge: cannot stand the player at %.1f %.1f %.1f", position.x,
                position.y, position.z);
      return;
    }
    sa::TurnPlayer(heading);
    sa::SetPlayerHeading(heading);
  }
  session.last_position = position;
  core::Log("bridge: the player came back");
}

bool HasReturned(Session& session) {
  if (!session.resume) {
    return false;
  }
  const auto [place, player] = *session.resume;
  World* world = GuestAt(session, place);
  if (world->guest.IsBroken()) {
    session.resume.reset();
    return false;
  }
  multiverse::PlayerState fresh = {};
  if (!world->guest.IsReady(&fresh)) {
    return false;
  }
  world->guest.PlacePlayer(player);
  sa::FreezePlayer(true);
  sa::SetPlayerVisible(false);
  session.inside = place;
  session.last_position = PositionOf(player);
  session.resume.reset();
  core::Log("swap: back in world %zu at %.1f %.1f %.1f", place,
            player.position[0], player.position[1], player.position[2]);
  return true;
}

void Abandon(Session& session) {
  const portal::Anchor door = DoorAnchor(session, session.inside, kHostPlace);
  Travel(session, kHostPlace,
         Pose(Beyond(door, -kReturnBefore),
              door.heading + std::numbers::pi_v<float>));
}

}  // namespace multiverse::portals
