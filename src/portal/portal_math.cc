#include "portal/portal_math.h"

#include <algorithm>
#include <cmath>

namespace multiverse::portal {
namespace {

constexpr float kDegreesPerRadian = 57.29577951f;
// The guests describe their field of view as the horizontal one of a 4:3
// screen and widen it themselves.
constexpr float kGuestReferenceAspect = 4.0f / 3.0f;
constexpr float kMinimumNearClip = 0.3f;

Vector3 Subtract(const Vector3& a, const Vector3& b) {
  return {a.x - b.x, a.y - b.y, a.z - b.z};
}

float Dot(const Vector3& a, const Vector3& b) {
  return a.x * b.x + a.y * b.y + a.z * b.z;
}

Vector3 Turn(const Vector3& v, float radians) {
  const float cos = std::cos(radians);
  const float sin = std::sin(radians);
  return {v.x * cos - v.y * sin, v.x * sin + v.y * cos, v.z};
}

void Store(const Vector3& v, float* out) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

}  // namespace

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

std::array<Vector3, 4> Corners(const Portal& portal) {
  const Vector3 forward = Facing(portal.host.heading);
  const Vector3 right = {forward.y, -forward.x, 0.0f};
  const Vector3& floor = portal.host.floor;
  const float half = portal.width / 2.0f;
  const auto corner = [&](float side, float up) {
    return Vector3{floor.x + right.x * side, floor.y + right.y * side,
                   floor.z + up};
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

multiverse::CameraOverride GuestCamera(const Portal& portal, const View& view) {
  const float turn = portal.guest.heading - portal.host.heading;
  const Vector3 offset = Turn(Subtract(view.position, portal.host.floor), turn);
  const Vector3 position = {portal.guest.floor.x + offset.x,
                            portal.guest.floor.y + offset.y,
                            portal.guest.floor.z + offset.z};

  multiverse::CameraOverride camera = {};
  Store(position, camera.position);
  Store(Turn(view.forward, turn), camera.forward);
  Store(Turn(view.up, turn), camera.up);
  camera.fov_degrees =
      2.0f * kDegreesPerRadian *
      std::atan(view.tan_half_vertical_fov * kGuestReferenceAspect);

  // Depth of the nearest corner: everything closer lies before the doorway.
  float nearest = 0.0f;
  bool first = true;
  for (const Vector3& corner : Corners(portal)) {
    const float depth = Dot(Subtract(corner, view.position), view.forward);
    nearest = first ? depth : std::min(nearest, depth);
    first = false;
  }
  camera.near_clip = std::max(nearest, kMinimumNearClip);
  camera.enabled = 1;
  return camera;
}

}  // namespace multiverse::portal
