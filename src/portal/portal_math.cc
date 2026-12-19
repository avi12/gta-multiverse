#include "portal/portal_math.h"

#include <algorithm>
#include <cmath>

namespace multiverse::portal {
namespace {

// Beyond these in one frame the camera has cut rather than moved.
constexpr float kCutMetres = 5.0f;
constexpr float kCutCosine = 0.8f;

constexpr float kDegreesPerRadian = 57.29577951f;
constexpr float kMinimumNearClip = 0.3f;
constexpr float kHalf = 0.5f;
// Turns the tangent of half a field of view into the whole angle.
constexpr float kDegreesPerHalfAngleRadian = 2.0f * kDegreesPerRadian;

Vector3 Turn(const Vector3& vector, float radians) {
  const float cos = std::cos(radians);
  const float sin = std::sin(radians);
  return {vector.x * cos - vector.y * sin, vector.x * sin + vector.y * cos,
          vector.z};
}

Vector3 Carry(const Anchor& from, const Anchor& to, const Vector3& point) {
  const Vector3 offset =
      Turn(Subtract(point, from.floor), to.heading - from.heading);
  return {to.floor.x + offset.x, to.floor.y + offset.y, to.floor.z + offset.z};
}

multiverse::PlayerState Carry(const Anchor& from, const Anchor& to,
                              const multiverse::PlayerState& player) {
  const float turn = to.heading - from.heading;
  multiverse::PlayerState carried = player;
  core::Store(Carry(from, to, core::Load(player.position)), carried.position);
  core::Store(Carry(from, to, core::Load(player.camera_position)),
              carried.camera_position);
  core::Store(Turn(core::Load(player.camera_forward), turn),
              carried.camera_forward);
  core::Store(Turn(core::Load(player.camera_up), turn), carried.camera_up);
  carried.heading = player.heading + turn;
  return carried;
}

}  // namespace

View ViewOf(const multiverse::CameraOverride& camera,
            float tan_half_vertical_fov) {
  return {core::Load(camera.position), core::Load(camera.forward),
          core::Load(camera.up), tan_half_vertical_fov};
}

float HeadingOf(const Vector3& direction) {
  return std::atan2(-direction.x, direction.y);
}

multiverse::PlayerState ToGuest(const Portal& portal,
                                const multiverse::PlayerState& host) {
  return Carry(portal.host, portal.guest, host);
}

Vector3 Facing(float heading) {
  return {-std::sin(heading), std::cos(heading), 0.0f};
}

Anchor DoorwayAhead(const multiverse::PlayerState& player, float metres,
                    float centre_height) {
  const Vector3 forward = Facing(player.heading);
  return {{player.position[0] + forward.x * metres,
           player.position[1] + forward.y * metres,
           player.position[2] - centre_height},
          player.heading};
}

bool Crossed(const Anchor& door, float width, const Vector3& from,
             const Vector3& to) {
  const Vector3 forward = Facing(door.heading);
  const Vector3 before = Subtract(from, door.floor);
  const Vector3 after = Subtract(to, door.floor);
  const float sideways = after.x * forward.y - after.y * forward.x;
  constexpr float kMaxHeight = 3.0f;
  return Dot(before, forward) < 0.0f && Dot(after, forward) >= 0.0f &&
         std::abs(sideways) <= width * kHalf && std::abs(after.z) <= kMaxHeight;
}

std::array<Vector3, 4> Corners(const Portal& portal) {
  const Vector3 forward = Facing(portal.host.heading);
  const Vector3 right = {forward.y, -forward.x, 0.0f};
  const Vector3& floor = portal.host.floor;
  const float half = portal.width * kHalf;
  const auto corner = [&](float side, float rise) {
    return Vector3{floor.x + right.x * side, floor.y + right.y * side,
                   floor.z + rise};
  };
  return {corner(-half, 0.0f), corner(-half, portal.height), corner(half, 0.0f),
          corner(half, portal.height)};
}

bool IsInFront(const Portal& portal, const View& view) {
  return Dot(Subtract(view.position, portal.host.floor),
             Facing(portal.host.heading)) < 0.0f;
}

float Distance(const Portal& portal, const View& view) {
  const Vector3 offset = Subtract(view.position, portal.host.floor);
  return std::hypot(offset.x, offset.y);
}

View Ahead(const View& before, const View& now, float frames) {
  const Vector3 moved = Subtract(now.position, before.position);
  const bool is_cut = Dot(moved, moved) > kCutMetres * kCutMetres ||
                      Dot(before.forward, now.forward) < kCutCosine;
  if (is_cut) {
    return now;
  }
  const auto carried = [frames](const Vector3& from, const Vector3& to) {
    return Add(to, Scale(Subtract(to, from), frames));
  };
  return {carried(before.position, now.position),
          Normalized(carried(before.forward, now.forward)),
          Normalized(carried(before.up, now.up)), now.tan_half_vertical_fov};
}

multiverse::CameraOverride GuestCamera(const Portal& portal, const View& view) {
  const float turn = portal.guest.heading - portal.host.heading;
  multiverse::CameraOverride camera = {};
  core::Store(Carry(portal.host, portal.guest, view.position), camera.position);
  core::Store(Turn(view.forward, turn), camera.forward);
  core::Store(Turn(view.up, turn), camera.up);
  camera.fov_degrees =
      kDegreesPerHalfAngleRadian *
      std::atan(view.tan_half_vertical_fov * multiverse::kGuestReferenceAspect);

  // Depth of the nearest corner: everything closer lies before the doorway.
  float nearest = 0.0f;
  bool is_first = true;
  for (const Vector3& corner : Corners(portal)) {
    const float depth = Dot(Subtract(corner, view.position), view.forward);
    nearest = is_first ? depth : std::min(nearest, depth);
    is_first = false;
  }
  camera.near_clip = std::max(nearest, kMinimumNearClip);
  camera.enabled = 1;
  return camera;
}

}  // namespace multiverse::portal
