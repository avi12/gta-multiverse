// The arrival spot and the doorway back.
#include "plugins/gta5/visit/doorstep.h"

#include <cmath>
#include <numbers>

#include "plugins/gta5/camera_math.h"
#include "portal/portal_math.h"

namespace multiverse::gta5 {
namespace {

constexpr float kPastDoorway = 1.0F;
constexpr float kBodyHeight = 1.0F;  // A ped's centre above its feet.
constexpr float kPlaceAhead = 4.0F;

}  // namespace

portal::Anchor ReturnDoorway(float heading) {
  const float arriving = std::isfinite(heading) ? heading : 0.0F;
  return {{kDoorwayAnchor.x, kDoorwayAnchor.y, kDoorwayAnchor.z},
          arriving + std::numbers::pi_v<float>};
}

portal::Vector3 ArrivalPoint(const portal::Anchor& doorway) {
  // The doorway faces back, so past it on arrival is against its heading.
  const portal::Vector3 back = portal::Facing(doorway.heading);
  return {doorway.floor.x - (back.x * kPastDoorway),
          doorway.floor.y - (back.y * kPastDoorway),
          doorway.floor.z + kBodyHeight};
}

portal::Anchor DoorwayAhead(const portal::Vector3& centre,
                            const portal::Vector3& forward) {
  const float heading = portal::HeadingOf(forward);
  const portal::Vector3 ahead = portal::Facing(heading);
  return {{centre.x + (ahead.x * kPlaceAhead),
           centre.y + (ahead.y * kPlaceAhead), centre.z - kBodyHeight},
          heading};
}

}  // namespace multiverse::gta5
