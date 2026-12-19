// The swappable half of the portals: what the host plugin calls. Rebuild it
// and the running game picks it up.

#include <windows.h>

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "plugins/portals/gameplay/frames.h"
#include "plugins/portals/gameplay_api.h"
#include "plugins/portals/session.h"
#include "sa/addresses.h"
#include "sa/input/escape_guard.h"

namespace multiverse::portals {
namespace {

constexpr int kGameStateInGame = 9;
constexpr float kMaxStepSeconds = 0.1f;

float SecondsSinceLastFrame(Session& session) {
  LARGE_INTEGER now = {};
  LARGE_INTEGER frequency = {};
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  const float seconds =
      static_cast<float>(now.QuadPart - session.last_tick.QuadPart) /
      static_cast<float>(frequency.QuadPart);
  session.last_tick = now;
  return seconds < kMaxStepSeconds ? seconds : kMaxStepSeconds;
}

}  // namespace
}  // namespace multiverse::portals

using multiverse::portals::Session;

bool MultiverseGameplayAttach(std::uint32_t version, std::size_t session_size,
                              const wchar_t* log) {
  const bool is_compatible = version == multiverse::portals::kSessionVersion &&
                             session_size == sizeof(Session);
  if (is_compatible) {
    multiverse::core::AppendLog(log);
  }
  return is_compatible;
}

void MultiverseGameplayFrame(Session* session) {
  using multiverse::portals::Device;
  using multiverse::portals::kGameStateInGame;
  const float seconds = multiverse::portals::SecondsSinceLastFrame(*session);
  const bool is_outside_game =
      Device() == nullptr ||
      *multiverse::core::FromAddress<const int*>(
          multiverse::sa::address::kGameState) != kGameStateInGame;
  if (is_outside_game) {
    return;
  }
  multiverse::sa::GuardEscape(
      multiverse::portals::GameWindow(),
      session->inside != multiverse::portals::kHostPlace);
  multiverse::portals::Play(*session, seconds);
}

void MultiverseGameplayAfterWorld(Session* session) {
  multiverse::portals::DrawInHostWorld(*session);
}

void MultiverseGameplayAfterHud(Session* session) {
  multiverse::portals::DrawOverHost(*session);
}
