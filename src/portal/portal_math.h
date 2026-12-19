// Where a portal stands in the host world, where it leads in the guest world,
// and the guest camera that makes it look like a doorway between the two.

#ifndef GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_
#define GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_

#include <array>

#include "engine_api/engine_api.h"

namespace multiverse::portal {

// Both worlds are Z-up; a heading of 0 faces +Y and turns counter-clockwise.
struct Vector3 {
  float x;
  float y;
  float z;
};

// A spot on the ground and the direction of travel through the doorway there.
struct Anchor {
  Vector3 floor;
  float heading;
};

inline constexpr float kDoorwayWidth = 3.0f;
inline constexpr float kDoorwayHeight = 4.0f;

struct Portal {
  Anchor host{};
  Anchor guest{};
  float width = kDoorwayWidth;
  float height = kDoorwayHeight;
};

// The host's camera: unit forward and up vectors, and the tangent of half its
// vertical field of view.
struct View {
  Vector3 position;
  Vector3 forward;
  Vector3 up;
  float tan_half_vertical_fov;
};

// The unit vector a heading faces.
Vector3 Facing(float heading);

// The anchor `metres` in front of a player, on the ground under their feet.
Anchor DoorwayAhead(const multiverse::PlayerState& player, float metres,
                    float centre_height);

// Whether someone moving from `from` to `to` (body centres) walked through the
// doorway at `door` in its direction of travel.
bool Crossed(const Anchor& door, float width, const Vector3& from,
             const Vector3& to);

// Bottom-left, top-left, bottom-right and top-right of the doorway in the
// host world (a triangle strip).
std::array<Vector3, 4> Corners(const Portal& portal);

// Horizontal distance from the doorway, and whether `view` is on the near
// side of it, from where it can be seen.
bool IsInFront(const Portal& portal, const View& view);
float Distance(const Portal& portal, const View& view);

// The guest camera that shows what `view` would see through the doorway.
multiverse::CameraOverride GuestCamera(const Portal& portal, const View& view);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_
