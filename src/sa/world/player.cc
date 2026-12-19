// Calls the game functions that read and move the local player.

#include "sa/world/player.h"

#include <cstdint>

#include "core/memory/memory.h"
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
  return core::FromAddress<FindPlayerPedFn>(address::kFindPlayerPed)(
      kLocalPlayer);
}

float* MoveBlend() {
  const auto* player = static_cast<const char*>(LocalPlayer());
  if (!player) {
    return nullptr;
  }
  auto* data = *core::FromAddress<char* const*>(core::AddressOf(player) +
                                                address::kPedPlayerDataOffset);
  if (!data) {
    return nullptr;
  }
  return core::FromAddress<float*>(core::AddressOf(data) +
                                   address::kPlayerDataMoveBlendOffset);
}

}  // namespace

Vector3 PlayerPosition() {
  Vector3 position{};
  core::FromAddress<FindPlayerCoorsFn>(address::kFindPlayerCoors)(&position,
                                                                  kLocalPlayer);
  return position;
}

float PlayerHeading() {
  const auto* player = static_cast<const char*>(LocalPlayer());
  if (!player) {
    return 0.0f;
  }
  return *core::FromAddress<const float*>(core::AddressOf(player) +
                                          address::kPedHeadingCurrentOffset);
}

bool TeleportPlayer(const Vector3& position) {
  void* player = LocalPlayer();
  if (!player) {
    return false;
  }
  auto* vtable = *static_cast<TeleportFn**>(player);
  vtable[address::kEntityTeleportVtableSlot](player, position, false);
  return true;
}

bool TurnPlayer(float radians) {
  if (!LocalPlayer()) {
    return false;
  }
  SetPlayerHeading(radians);
  core::FromAddress<CameraBehindFn>(address::kCameraBehindPlayer)(
      core::FromAddress<void*>(address::kTheCamera));
  return true;
}

void SetPlayerHeading(float radians) {
  auto* player = static_cast<std::uint8_t*>(LocalPlayer());
  if (!player) {
    return;
  }
  core::FromAddress<SetHeadingFn>(address::kPlaceableSetHeading)(player,
                                                                 radians);
  *core::FromAddress<float*>(core::AddressOf(player) +
                             address::kPedHeadingCurrentOffset) = radians;
  *core::FromAddress<float*>(core::AddressOf(player) +
                             address::kPedHeadingGoalOffset) = radians;
}

void SetPlayerVisible(bool is_visible) {
  const auto* player = static_cast<const char*>(LocalPlayer());
  if (!player) {
    return;
  }
  auto* flags = core::FromAddress<std::uint32_t*>(core::AddressOf(player) +
                                                  address::kEntityFlagsOffset);
  *flags = is_visible ? *flags | address::kEntityVisibleFlag
                      : *flags & ~address::kEntityVisibleFlag;
}

float PlayerGait() {
  const float* blend = MoveBlend();
  return blend ? *blend : 0.0f;
}

void SetPlayerGait(float gait) {
  if (float* blend = MoveBlend()) {
    *blend = gait;
  }
}

std::optional<float> GroundHeight(const Vector3& position) {
  bool is_found = false;
  const float height =
      core::FromAddress<FindGroundZFn>(address::kFindGroundZFor3DCoord)(
          position.x, position.y, position.z, &is_found, nullptr);
  if (!is_found) {
    return std::nullopt;
  }
  return height;
}

void FadeIn(float seconds) {
  core::FromAddress<CameraFadeFn>(address::kCameraFade)(
      core::FromAddress<void*>(address::kTheCamera), seconds, kFadeInDirection);
}

}  // namespace multiverse::sa
