// Checks the walk into Los Santos and back: the crossing count, the arrival
// spot and the doorway back. Exits non-zero on failure.
#include <cstdio>

#include "bridge/channel.h"
#include "plugins/gta5/visit/doorstep.h"
#include "portal/portal_math.h"

namespace {

namespace portal = multiverse::portal;

bool Check(bool is_true, const char* what) {
  if (!is_true) {
    std::printf("FAIL %s\n", what);
  }

  return is_true;
}

bool CountsEachWalkOnce() {
  bridge::CrossingWatch watch(2);
  const bool is_leftover_ignored = !watch.Take(2);
  const bool is_first_taken = watch.Take(3);
  const bool is_repeat_ignored = !watch.Take(3);
  const bool is_restart_ignored = !watch.Take(0);
  const bool is_next_taken = watch.Take(1);
  return Check(is_leftover_ignored, "leftover count") &&
         Check(is_first_taken && is_repeat_ignored, "one walk, once") &&
         Check(is_restart_ignored, "writer restart") &&
         Check(is_next_taken, "walk after a restart");
}

bool WalksBackOnlyBackwards(float heading) {
  const portal::Anchor doorway = multiverse::gta5::ReturnDoorway(heading);
  const portal::Vector3 arrival = multiverse::gta5::ArrivalPoint(doorway);
  const portal::Vector3 onward = portal::Facing(heading);
  const portal::Vector3 further = {arrival.x + onward.x, arrival.y + onward.y,
                                   arrival.z};
  const portal::Vector3 behind = {arrival.x - (onward.x * 2.0F),
                                  arrival.y - (onward.y * 2.0F), arrival.z};
  const float width = portal::kDoorwayWidth;
  return Check(!portal::Crossed(doorway, width, arrival, further),
               "walking on") &&
         Check(portal::Crossed(doorway, width, arrival, behind),
               "walking back") &&
         Check(!portal::Crossed(doorway, width, behind, arrival),
               "arriving again");
}

}  // namespace

int main() {
  const bool is_passed = CountsEachWalkOnce() && WalksBackOnlyBackwards(0.0F) &&
                         WalksBackOnlyBackwards(2.3F);
  std::printf("%s\n", is_passed ? "PASSED" : "FAILED");
  return is_passed ? 0 : 1;
}
