// The swappable half of the portals: what the host plugin calls. Rebuild it
// and the running game picks it up.

#include <windows.h>

#include <algorithm>
#include <memory>
#include <span>
#include <utility>

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "plugins/portals/gameplay/frames.h"
#include "plugins/portals/gameplay/hooks/after_effects.h"
#include "plugins/portals/gameplay/swap/handover.h"
#include "plugins/portals/gameplay_api.h"
#include "plugins/portals/session.h"
#include "sa/addresses.h"
#include "sa/input/escape_guard.h"

namespace multiverse::portals {
namespace {

float SecondsSinceLastFrame(Session& session) {
  LARGE_INTEGER now = {};
  LARGE_INTEGER frequency = {};
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  const float seconds =
      static_cast<float>(now.QuadPart - session.last_tick.QuadPart) /
      static_cast<float>(frequency.QuadPart);
  session.last_tick = now;
  return std::min(seconds, multiverse::kMaxStepSeconds);
}

Session& StateOf(void* state) {
  return *static_cast<Session*>(state);
}

}  // namespace
}  // namespace multiverse::portals

using multiverse::portals::GuestConfig;
using multiverse::portals::KeptRows;
using multiverse::portals::Session;
using multiverse::portals::StateOf;

void* MultiverseGameplayStart(const GuestConfig* guests,
                              std::size_t guest_count, const KeptRows* kept,
                              const wchar_t* log) {
  multiverse::core::AppendLog(log);
  auto session = std::make_unique<Session>();
  for (const GuestConfig& guest : std::span(guests, guest_count)) {
    auto world = std::make_unique<multiverse::portals::World>();
    world->paths = {guest.engine, guest.game_directory, guest.log};
    session->worlds.push_back(std::move(world));
  }
  multiverse::portals::RestoreRows(*session, *kept);
  multiverse::portals::TakeOver(*session, multiverse::portals::GameWindow());
  multiverse::portals::DrawAfterEffects(*session);
  return session.release();
}

void MultiverseGameplayStop(void* state, KeptRows* kept) {
  const std::unique_ptr<Session> session(&StateOf(state));
  multiverse::portals::StopDrawingAfterEffects();
  multiverse::portals::HandOver(*session, multiverse::portals::GameWindow());
  multiverse::portals::KeepRows(*session, *kept);
}

void MultiverseGameplayFrame(void* state) {
  using multiverse::portals::Device;
  Session& session = StateOf(state);
  const float seconds = multiverse::portals::SecondsSinceLastFrame(session);
  // Or the game's device reset would fail on the bridge's textures.
  const bool is_device_lost =
      Device() != nullptr && Device()->TestCooperativeLevel() != D3D_OK;
  if (is_device_lost) {
    session.bridge.ReleaseDevice();
  }
  for (const auto& world : session.worlds) {
    if (is_device_lost) {
      world->guest.LoseDevice();
    } else {
      world->guest.RestoreDevice();
    }
  }
  const bool is_outside_game =
      Device() == nullptr || *multiverse::core::FromAddress<const int*>(
                                 multiverse::sa::address::kGameState) !=
                                 multiverse::sa::address::kGameStateInGame;
  const bool is_skipped = is_outside_game || is_device_lost;
  if (is_skipped) {
    return;
  }
  multiverse::sa::GuardEscape(
      multiverse::portals::GameWindow(),
      session.inside != multiverse::portals::kHostPlace);
  multiverse::portals::Play(session, seconds);
}

// Drawn from the effects hook instead (hooks/after_effects.h).
void MultiverseGameplayAfterWorld(void* /*state*/) {
}

void MultiverseGameplayAfterHud(void* state) {
  multiverse::portals::DrawOverHost(StateOf(state));
}
