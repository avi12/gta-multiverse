// Player and camera actions, callable from the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_WORLD_PLAYER_H_
#define GTA_MULTIVERSE_SRC_SA_WORLD_PLAYER_H_

#include <optional>

#include "core/geometry.h"

namespace multiverse::sa {

using core::Vector3;

// Position of the local player (CJ).
Vector3 PlayerPosition();

// The way the player faces, in radians (0 north, counter-clockwise).
float PlayerHeading();

// Moves the local player to `position`. Returns false if there is no player.
bool TeleportPlayer(const Vector3& position);

// Turns the player to `radians` (0 faces north, counter-clockwise) and puts
// the camera behind them.
bool TurnPlayer(float radians);

// Turns the player only, leaving the camera where it is.
void SetPlayerHeading(float radians);

// Whether the player's character is drawn.
void SetPlayerVisible(bool is_visible);

// How fast the player is going: 0 standing, 1 walking, 2 running.
float PlayerGait();
void SetPlayerGait(float gait);

// Height of the first surface at or below `position`, if its collision is
// loaded.
std::optional<float> GroundHeight(const Vector3& position);

// Fades the screen in from black over `seconds`.
void FadeIn(float seconds);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WORLD_PLAYER_H_
