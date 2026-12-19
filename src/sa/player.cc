#include "sa/player.h"

#include <cstdint>

#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr int kLocalPlayer = -1;
constexpr short kFadeInDirection = 1;

using FindPlayerPedFn = void*(__cdecl*)(int);
using FindPlayerCoorsFn = Vector3*(__cdecl*)(Vector3*, int);
using TeleportFn = void(__thiscall*)(void*, Vector3, bool);
using CameraFadeFn = void(__thiscall*)(void*, float, short);
using SetHeadingFn = void(__thiscall*)(void*, float);
using FindGroundZFn = float(__cdecl*)(float, float, float, bool*, void**);
using CameraBehindFn = void(__thiscall*)(void*);

void* LocalPlayer() {
  return reinterpret_cast<FindPlayerPedFn>(address::kFindPlayerPed)(
      kLocalPlayer);
}

}  // namespace

Vector3 PlayerPosition() {
  Vector3 position{};
  reinterpret_cast<FindPlayerCoorsFn>(address::kFindPlayerCoors)(&position,
                                                                 kLocalPlayer);
  return position;
}

float PlayerHeading() {
  const auto* player = static_cast<const char*>(LocalPlayer());
  if (player == nullptr) {
    return 0.0f;
  }
  return *reinterpret_cast<const float*>(player +
                                         address::kPedHeadingCurrentOffset);
}

bool TeleportPlayer(const Vector3& position) {
  void* player = LocalPlayer();
  if (player == nullptr) {
    return false;
  }
  auto* vtable = *reinterpret_cast<TeleportFn**>(player);
  vtable[address::kEntityTeleportVtableSlot](player, position, false);
  return true;
}

bool TurnPlayer(float radians) {
  auto* player = static_cast<std::uint8_t*>(LocalPlayer());
  if (player == nullptr) {
    return false;
  }
  reinterpret_cast<SetHeadingFn>(address::kPlaceableSetHeading)(player,
                                                                radians);
  *reinterpret_cast<float*>(player + address::kPedHeadingCurrentOffset) =
      radians;
  *reinterpret_cast<float*>(player + address::kPedHeadingGoalOffset) = radians;
  reinterpret_cast<CameraBehindFn>(address::kCameraBehindPlayer)(
      reinterpret_cast<void*>(address::kTheCamera));
  return true;
}

std::optional<float> GroundHeight(const Vector3& position) {
  bool found = false;
  const float height =
      reinterpret_cast<FindGroundZFn>(address::kFindGroundZFor3DCoord)(
          position.x, position.y, position.z, &found, nullptr);
  if (!found) {
    return std::nullopt;
  }
  return height;
}

void FadeIn(float seconds) {
  reinterpret_cast<CameraFadeFn>(address::kCameraFade)(
      reinterpret_cast<void*>(address::kTheCamera), seconds, kFadeInDirection);
}

}  // namespace multiverse::sa
