#include "sa/player.h"

#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr int kLocalPlayer = -1;
constexpr short kFadeInDirection = 1;

using FindPlayerPedFn = void*(__cdecl*)(int);
using FindPlayerCoorsFn = Vector3*(__cdecl*)(Vector3*, int);
using TeleportFn = void(__thiscall*)(void*, Vector3, bool);
using CameraFadeFn = void(__thiscall*)(void*, float, short);

}  // namespace

Vector3 PlayerPosition() {
  Vector3 position{};
  reinterpret_cast<FindPlayerCoorsFn>(address::kFindPlayerCoors)(&position,
                                                                 kLocalPlayer);
  return position;
}

bool TeleportPlayer(const Vector3& position) {
  void* player =
      reinterpret_cast<FindPlayerPedFn>(address::kFindPlayerPed)(kLocalPlayer);
  if (player == nullptr) return false;
  auto* vtable = *reinterpret_cast<TeleportFn**>(player);
  vtable[address::kEntityTeleportVtableSlot](player, position, false);
  return true;
}

void FadeIn(float seconds) {
  reinterpret_cast<CameraFadeFn>(address::kCameraFade)(
      reinterpret_cast<void*>(address::kTheCamera), seconds, kFadeInDirection);
}

}  // namespace multiverse::sa
