#include "sa/boot_flow.h"

#include <cstdint>
#include <iterator>

#include "core/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

// gGameState values whose handlers play movies (logo, then intro).
constexpr int kFirstMovieState = 1;
constexpr int kLastMovieState = 4;
// Original handler of each movie state, in state order (disasm).
constexpr std::uint32_t kMovieStateHandlers[] = {0x748AF2, 0x748B17, 0x748BC9,
                                                 0x748B17};
static_assert(std::size(kMovieStateHandlers) ==
              kLastMovieState - kFirstMovieState + 1);

}  // namespace

bool SkipMovies() {
  bool ok = true;
  for (int state = kFirstMovieState; state <= kLastMovieState; ++state) {
    const core::Address entry =
        address::kGameStateJumpTable + state * sizeof(std::uint32_t);
    ok &= core::PatchDword("skip movie state", entry,
                           kMovieStateHandlers[state - kFirstMovieState],
                           address::kGameStateInitOnceCase);
  }
  return ok;
}

// Without the start-up request the menu never opens, so the state machine
// goes from the front end straight to starting a new game.
bool SkipMainMenu() {
  constexpr std::uint8_t kNop = 0x90;
  return core::PatchBytes("skip main menu", address::kRequestStartUpFrontEnd,
                          {0xC6, 0x05, 0x7B, 0x67, 0xBA, 0x00, 0x01},
                          {kNop, kNop, kNop, kNop, kNop, kNop, kNop});
}

}  // namespace multiverse::sa
