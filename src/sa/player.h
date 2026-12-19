// Player and camera actions, callable from the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_PLAYER_H_
#define GTA_MULTIVERSE_SRC_SA_PLAYER_H_

#include <optional>

namespace multiverse::sa {

struct Vector3 {
  float x;
  float y;
  float z;
};
static_assert(sizeof(Vector3) == 3 * sizeof(float));

// Position of the local player (CJ).
Vector3 PlayerPosition();

// The way the player faces, in radians (0 north, counter-clockwise).
float PlayerHeading();

// Moves the local player to `position`. Returns false if there is no player.
bool TeleportPlayer(const Vector3& position);

// Turns the player to `radians` (0 faces north, counter-clockwise) and puts
// the camera behind them.
bool TurnPlayer(float radians);

// Height of the first surface at or below `position`, if its collision is
// loaded.
std::optional<float> GroundHeight(const Vector3& position);

// Fades the screen in from black over `seconds`.
void FadeIn(float seconds);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_PLAYER_H_
