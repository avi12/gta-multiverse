// The worlds' rows of doorways. A doorway's position is derived from its row,
// never stored.

#include "plugins/portals/gameplay/places.h"

#include <numbers>

#include "core/files/log.h"

namespace multiverse::portals {
namespace {

constexpr float kDoorwayGap = 0.6f;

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

portal::Anchor DoorAnchor(const Session& session, std::size_t from,
                          std::size_t to) {
  const portal::Anchor& centre = session.hubs[from].centre;
  const float spacing = portal::kDoorwayWidth + kDoorwayGap;
  const float middle = static_cast<float>(session.worlds.size() - 1) / 2.0f;
  const float right =
      (static_cast<float>(DoorSlot(from, to)) - middle) * spacing;
  const portal::Vector3 forward = portal::Facing(centre.heading);
  return {{centre.floor.x + forward.y * right,
           centre.floor.y - forward.x * right, centre.floor.z},
          centre.heading};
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
  core::Log("doorways of world %zu at %.1f %.1f %.1f", place,
            hub.centre.floor.x, hub.centre.floor.y, hub.centre.floor.z);
}

portal::Vector3 Beyond(const portal::Anchor& anchor, float metres) {
  const portal::Vector3 forward = portal::Facing(anchor.heading);
  return {anchor.floor.x + forward.x * metres,
          anchor.floor.y + forward.y * metres, anchor.floor.z + kBodyHeight};
}

multiverse::PlayerState Pose(const portal::Vector3& position, float heading) {
  return {.position = {position.x, position.y, position.z}, .heading = heading};
}

portal::Vector3 PositionOf(const multiverse::PlayerState& player) {
  return {player.position[0], player.position[1], player.position[2]};
}

}  // namespace multiverse::portals
