// The worlds' rows of doorways. A doorway's position is derived from its row,
// never stored.

#include "plugins/portals/gameplay/places.h"

#include <cmath>
#include <numbers>
#include <optional>

#include "core/files/log.h"
#include "sa/world/player.h"

namespace multiverse::portals {
namespace {

constexpr float kDoorwayGap = 0.6f;
// Ground is looked for this far above a row, and believed this far from it.
constexpr float kGroundSearchAbove = 2.0f;
constexpr float kGroundReach = 5.0f;

}  // namespace

World* GuestAt(Session& session, std::size_t place) {
  const bool is_host = place == kHostPlace;
  return is_host ? nullptr : session.worlds[place - 1].get();
}

std::size_t PlaceCount(const Session& session) {
  return session.worlds.size() + 1;
}

std::size_t DoorSlot(std::size_t from, std::size_t to) {
  const bool is_after = to > from;
  return is_after ? to - 1 : to;
}

namespace {

// The doorway `slot` places along `from`'s row, standing at `floor`.
portal::Anchor RowAnchor(const Session& session, std::size_t from,
                         std::size_t slot, std::optional<float> floor) {
  const portal::Anchor& centre = session.hubs[from].centre;
  const float spacing = portal::kDoorwayWidth + kDoorwayGap;
  const float middle = static_cast<float>(session.worlds.size() - 1) / 2.0f;
  const float right = (static_cast<float>(slot) - middle) * spacing;
  const portal::Vector3 forward = portal::Facing(centre.heading);
  return {{centre.floor.x + forward.y * right,
           centre.floor.y - forward.x * right, floor.value_or(centre.floor.z)},
          centre.heading};
}

// `ground`, if it is near enough to a row's to be where a doorway stands.
std::optional<float> Believable(const Hub& hub, std::optional<float> ground) {
  const bool is_believable =
      ground && std::abs(*ground - hub.centre.floor.z) < kGroundReach;
  return is_believable ? ground : std::nullopt;
}

}  // namespace

portal::Anchor DoorAnchor(const Session& session, std::size_t from,
                          std::size_t to) {
  return RowAnchor(session, from, DoorSlot(from, to),
                   session.hubs[from].floors[to]);
}

portal::Anchor BridgeAnchor(Session& session) {
  const std::size_t from = session.inside;
  Hub& hub = session.hubs[from];
  // One past the last guest's, so the others stay where they are.
  const std::size_t slot = session.worlds.size();
  if (!hub.bridge_floor) {
    const portal::Anchor door = RowAnchor(session, from, slot, std::nullopt);
    const portal::Vector3 above = {door.floor.x, door.floor.y,
                                   door.floor.z + kGroundSearchAbove};
    World* const world = GuestAt(session, from);
    hub.bridge_floor = Believable(hub, world ? world->guest.GroundHeight(above)
                                             : sa::GroundHeight(above));
  }
  return RowAnchor(session, from, slot, hub.bridge_floor);
}

portal::Portal Link(const Session& session, std::size_t from, std::size_t to) {
  portal::Portal link;
  link.host = DoorAnchor(session, from, to);
  // Walking in here comes out of the far end, the opposite way to walking in
  // there.
  link.guest = DoorAnchor(session, to, from);
  link.guest.heading += std::numbers::pi_v<float>;
  return link;
}

bool IsOpen(Session& session, std::size_t place) {
  if (!session.hubs[place].is_placed) {
    return false;
  }
  const World* world = GuestAt(session, place);
  if (!world) {
    return true;
  }
  multiverse::PlayerState player = {};
  return world->guest.IsReady(&player);
}

void PlaceHub(Session& session, std::size_t place, const portal::Vector3& feet,
              float heading, float metres) {
  const portal::Vector3 forward = portal::Facing(heading);
  Hub& hub = session.hubs[place];
  hub.centre = {
      {feet.x + forward.x * metres, feet.y + forward.y * metres, feet.z},
      heading};
  hub.is_placed = true;
  hub.floors = {};
  hub.bridge_floor.reset();
  core::Log("doorways of world %zu at %.1f %.1f %.1f", place,
            hub.centre.floor.x, hub.centre.floor.y, hub.centre.floor.z);
}

namespace {

// Asks `from`'s world for the ground under its doorway into `to`.
void SettleFloor(Session& session, std::size_t from, std::size_t to) {
  Hub& hub = session.hubs[from];
  const portal::Anchor door = DoorAnchor(session, from, to);
  const portal::Vector3 above = {door.floor.x, door.floor.y,
                                 hub.centre.floor.z + kGroundSearchAbove};
  World* world = GuestAt(session, from);
  const std::optional<float> ground = Believable(
      hub, world ? world->guest.GroundHeight(above) : sa::GroundHeight(above));
  if (ground) {
    hub.floors[to] = ground;
    core::Log("doorway of world %zu into %zu stands at %.2f", from, to,
              *ground);
  }
}

void SettleRow(Session& session, std::size_t from) {
  const Hub& hub = session.hubs[from];
  for (std::size_t i_to = 0; i_to < PlaceCount(session); ++i_to) {
    const bool is_settled = i_to == from || hub.floors[i_to].has_value();
    if (!is_settled) {
      SettleFloor(session, from, i_to);
    }
  }
}

}  // namespace

void SettleFloors(Session& session) {
  for (std::size_t i_from = 0; i_from < PlaceCount(session); ++i_from) {
    if (session.hubs[i_from].is_placed) {
      SettleRow(session, i_from);
    }
  }
}

portal::Vector3 Beyond(const portal::Anchor& anchor, float metres) {
  const portal::Vector3 forward = portal::Facing(anchor.heading);
  return {anchor.floor.x + forward.x * metres,
          anchor.floor.y + forward.y * metres, anchor.floor.z + kBodyHeight};
}

multiverse::PlayerState Pose(const portal::Vector3& position, float heading) {
  multiverse::PlayerState player = {.heading = heading};
  core::Store(position, player.position);
  return player;
}

portal::Vector3 PositionOf(const multiverse::PlayerState& player) {
  return core::Load(player.position);
}

}  // namespace multiverse::portals
