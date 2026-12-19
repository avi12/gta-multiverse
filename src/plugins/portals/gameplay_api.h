// The C ABI of multiverse_gameplay.dll, the swappable half of the portals, and
// all the host plugin knows about it. Everything else, state included, lives in
// the DLL, so it can change freely while the game runs. A change here needs a
// game restart.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_

#include <windows.h>

#include <cstddef>

namespace multiverse::portals {

constexpr std::size_t kKeptRows = 3;

struct GuestConfig {
  const wchar_t* engine;          // The guest DLL.
  const wchar_t* game_directory;  // That game's install folder.
  const wchar_t* log;
};

// What a swap hands from one gameplay DLL to the next: where each world's row
// of doorways stands.
struct KeptRows {
  struct Row {
    float floor[3];
    float heading;
    bool is_placed;
  };
  Row rows[kKeptRows];
};

}  // namespace multiverse::portals

extern "C" {

// Creates the gameplay state for these guests, logging to `log`.
__declspec(dllexport) void* MultiverseGameplayStart(
    const multiverse::portals::GuestConfig* guests, std::size_t guest_count,
    const multiverse::portals::KeptRows* kept, const wchar_t* log);
// Brings the player home, shuts the guests down and frees the state. `kept`
// receives the rows. Between frames.
__declspec(dllexport) void MultiverseGameplayStop(
    void* state, multiverse::portals::KeptRows* kept);
// Between frames.
__declspec(dllexport) void MultiverseGameplayFrame(void* state);
// Inside the scene, after the world.
__declspec(dllexport) void MultiverseGameplayAfterWorld(void* state);
// Inside the scene, after the HUD.
__declspec(dllexport) void MultiverseGameplayAfterHud(void* state);
}

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_PORTALS_GAMEPLAY_API_H_
