// Patches the game state machine to skip the movies and the main menu.

#include "sa/boot/boot_flow.h"

#include <cstdint>
#include <iterator>

#include "core/memory/patch.h"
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
// `mov byte [FrontEndMenuManager + m_bStartUpFrontEndRequested], 1` (disasm).
constexpr std::initializer_list<std::uint8_t> kRequestStartUpInstruction = {
    0xC6, 0x05, 0x7B, 0x67, 0xBA, 0x00, 0x01};

}  // namespace

bool SkipMovies() {
  bool is_patched = true;
  for (int i_state = kFirstMovieState; i_state <= kLastMovieState; ++i_state) {
    const core::Address entry =
        address::kGameStateJumpTable + i_state * sizeof(std::uint32_t);
    is_patched &=
        core::PatchDword("skip movie state", entry,
                         kMovieStateHandlers[i_state - kFirstMovieState],
                         address::kGameStateInitOnceCase);
  }
  return is_patched;
}

// Without the start-up request the menu never opens, so the state machine
// goes from the front end straight to starting a new game.
bool SkipMainMenu() {
  return core::PatchBytes("skip main menu", address::kRequestStartUpFrontEnd,
                          kRequestStartUpInstruction,
                          {core::kNop, core::kNop, core::kNop, core::kNop,
                           core::kNop, core::kNop, core::kNop});
}

}  // namespace multiverse::sa
