// The bridge doorway stands at the end of the current world's row, one past the
// last world's.

#include "plugins/portals/gameplay/bridge/peer.h"

#include <array>
#include <optional>
#include <string_view>

#include "core/windows/foreground.h"
#include "plugins/portals/gameplay/frames.h"
#include "plugins/portals/gameplay/places.h"
#include "portal/portal_renderer.h"

namespace multiverse::portals {
namespace {

// The programs the peer world runs as.
constexpr std::array<std::wstring_view, 2> kPeerPrograms = {
    L"GTA5_Enhanced.exe", L"GTA5.exe"};

}  // namespace

std::optional<portal::Anchor> PeerDoor(Session& session) {
  const bool is_wanted =
      session.hubs[session.inside].is_placed && session.bridge.Connect();
  if (!is_wanted) {
    return std::nullopt;
  }
  return BridgeAnchor(session);
}

bool PlayPeer(Session& session, const core::View& view,
              const portal::Vector3& before, const portal::Vector3& position,
              float heading) {
  const bool has_entered = session.bridge.Enter(before, position);
  if (const std::optional<portal::Anchor> door = PeerDoor(session)) {
    session.bridge.Update(Device(), *door, view, position, heading);
  }
  if (has_entered) {
    core::BringProgramToFront(kPeerPrograms);
  }
  return has_entered;
}

void ShowPeerInGuest(Session& session, World& current, const core::View& view) {
  const std::optional<portal::Picture> shown = session.bridge.Shown();
  const std::optional<portal::Anchor> door = PeerDoor(session);
  const bool is_known = shown && door;
  if (!is_known) {
    return;
  }
  const portal::Portal here = {.host = *door};
  const bool is_seen = portal::IsInFront(here, view);
  if (is_seen) {
    current.guest.CapturePicture(session.worlds.size(), shown->frame,
                                 shown->view);
  }
}

}  // namespace multiverse::portals
