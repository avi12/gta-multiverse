// Player and camera actions, callable from the game thread.

#ifndef GTA_MULTIVERSE_SRC_SA_PLAYER_H_
#define GTA_MULTIVERSE_SRC_SA_PLAYER_H_

namespace multiverse::sa {

struct Vector3 {
  float x;
  float y;
  float z;
};
static_assert(sizeof(Vector3) == 12);

// Position of the local player (CJ).
Vector3 PlayerPosition();

// Moves the local player to `position`. Returns false if there is no player.
bool TeleportPlayer(const Vector3& position);

// Fades the screen in from black over `seconds`.
void FadeIn(float seconds);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_PLAYER_H_
