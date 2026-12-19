// Where a portal stands in the host world, where it leads in the guest world,
// and the guest camera that makes it look like a doorway between the two.

#ifndef GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_
#define GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_

#include <array>

#include "core/geometry.h"
#include "engine_api/engine_api.h"

namespace multiverse::portal {

// Both worlds are Z-up; a heading of 0 faces +Y and turns counter-clockwise.
using core::Vector3;
using core::View;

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

// The unit vector a heading faces, and the heading of a direction.
Vector3 Facing(float heading);
float HeadingOf(const Vector3& direction);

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

// The same player, as they stand relative to the other side of the doorway.
multiverse::PlayerState ToGuest(const Portal& portal,
                                const multiverse::PlayerState& host);

// Where a camera going from `before` to `now` in one frame will be `frames`
// later. A cut (a jump or a sharp turn) is not carried on.
View Ahead(const View& before, const View& now, float frames);

// The guest camera that shows what `view` would see through the doorway.
multiverse::CameraOverride GuestCamera(const Portal& portal, const View& view);

// Where a guest camera stands, as a view with the given lens.
View ViewOf(const multiverse::CameraOverride& camera,
            float tan_half_vertical_fov);

}  // namespace multiverse::portal

#endif  // GTA_MULTIVERSE_SRC_PORTAL_PORTAL_MATH_H_
