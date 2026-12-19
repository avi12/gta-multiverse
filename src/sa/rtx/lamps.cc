// Reads CCoronas::aCoronas.

#include "sa/rtx/lamps.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/geometry.h"
#include "core/memory/memory.h"

namespace multiverse::rtx {
namespace {

// CRegisteredCorona (sdk CRegisteredCorona.h).
constexpr std::size_t kCoronaStride = 0x3C;
constexpr std::size_t kCoronaIdOffset = 0xC;
constexpr std::size_t kCoronaFarClipOffset = 0x1C;
constexpr std::size_t kCoronaColourOffset = 0x2C;
constexpr std::size_t kCoronaFadeOffset = 0x30;
constexpr std::size_t kCoronaFlagsOffset = 0x36;
constexpr std::size_t kCoronaEntityOffset = 0x38;
constexpr std::uint8_t kCoronaAttached = 0x10;
// CPlaceable::m_matrix, and CMatrix's right, forward, up and position rows.
constexpr std::size_t kEntityMatrixOffset = 0x14;
constexpr std::size_t kMatrixRowStride = 0x10;
// Coronas with a farther clip than this are the sun, moon and sky effects.
constexpr float kSkyFarClip = 1500.0f;
constexpr float kByte = 255.0f;
// Positions are compared to the nearest quarter metre.
constexpr float kSteps = 4.0f;
constexpr float kFullConeDegrees = 180.0f;
constexpr float kMinimumDarkness = 0.05f;
constexpr std::uint64_t kLampHash = 0x5341'0000'0001'0000;

template <typename Value>
Value Read(core::Address address) {
  return *core::FromAddress<const Value*>(address);
}

int Steps(float value) {
  return static_cast<int>(std::lround(value * kSteps));
}

// An attached corona's position is relative to its entity.
core::Vector3 WorldPosition(core::Address corona) {
  const auto local = Read<core::Vector3>(corona);
  const auto entity = Read<core::Address>(corona + kCoronaEntityOffset);
  const bool is_attached =
      entity != 0 &&
      (Read<std::uint8_t>(corona + kCoronaFlagsOffset) & kCoronaAttached) != 0;
  const core::Address matrix =
      is_attached ? Read<core::Address>(entity + kEntityMatrixOffset) : 0;
  const bool is_in_world = matrix == 0;
  if (is_in_world) {
    return local;
  }
  const auto right = Read<core::Vector3>(matrix);
  const auto forward = Read<core::Vector3>(matrix + kMatrixRowStride);
  const auto upward = Read<core::Vector3>(matrix + 2 * kMatrixRowStride);
  const auto origin = Read<core::Vector3>(matrix + 3 * kMatrixRowStride);
  return {.x = origin.x + right.x * local.x + forward.x * local.y +
               upward.x * local.z,
          .y = origin.y + right.y * local.x + forward.y * local.y +
               upward.y * local.z,
          .z = origin.z + right.z * local.x + forward.z * local.y +
               upward.z * local.z};
}

}  // namespace

Lamps::~Lamps() {
  for (Lamp& lamp : lamps_) {
    Remove(lamp);
  }
}

void Lamps::Remove(Lamp& lamp) const {
  const bool has_light = lamp.light != nullptr;
  if (has_light) {
    api_.destroy_light(lamp.light);
    lamp = {};
  }
}

void Lamps::Draw(const Settings& settings, float darkness) {
  const bool is_dark = darkness > kMinimumDarkness && settings.lamp > 0.0f;
  for (std::size_t i_lamp = 0; i_lamp < lamps_.size(); ++i_lamp) {
    const core::Address corona = sa::address::kCoronas + i_lamp * kCoronaStride;
    const bool is_lit =
        is_dark && Read<std::uint32_t>(corona + kCoronaIdOffset) != 0 &&
        Read<std::uint8_t>(corona + kCoronaFadeOffset) != 0 &&
        Read<float>(corona + kCoronaFarClipOffset) < kSkyFarClip;
    if (is_lit) {
      Put(settings, darkness, i_lamp);
    } else {
      Remove(lamps_[i_lamp]);
    }
  }
}

void Lamps::Put(const Settings& settings, float darkness, std::size_t i_lamp) {
  Lamp& lamp = lamps_[i_lamp];
  const core::Address corona = sa::address::kCoronas + i_lamp * kCoronaStride;
  const core::Vector3 position = WorldPosition(corona);
  // CRGBA: red, green, blue.
  const auto red = Read<std::uint8_t>(corona + kCoronaColourOffset);
  const auto green = Read<std::uint8_t>(corona + kCoronaColourOffset + 1);
  const auto blue = Read<std::uint8_t>(corona + kCoronaColourOffset + 2);
  const float strength = settings.lamp * darkness / kByte;
  const std::array<int, kKeySize> key = {
      Steps(position.x),
      Steps(position.y),
      Steps(position.z),
      red,
      green,
      blue,
      Steps(strength * kByte + settings.lamp_radius * kByte)};
  const bool is_current = lamp.light != nullptr && key == lamp.key;
  if (!is_current) {
    Remove(lamp);
    lamp.key = key;
    const SphereLightInfo sphere = {
        .type = StructType::kSphereLight,
        .next = nullptr,
        .position = {position.x, position.y, position.z},
        .radius = settings.lamp_radius,
        .has_shaping = 0,
        .shaping_direction = {0.0f, 0.0f, -1.0f},
        .shaping_cone_degrees = kFullConeDegrees,
        .shaping_softness = 0.0f,
        .shaping_focus = 0.0f,
        .volumetric_scale = 1.0f};
    const LightInfo light = {.type = StructType::kLight,
                             .next = &sphere,
                             .hash = kLampHash + i_lamp,
                             .radiance = {static_cast<float>(red) * strength,
                                          static_cast<float>(green) * strength,
                                          static_cast<float>(blue) * strength}};
    api_.create_light(&light, &lamp.light);
  }
  const bool has_light = lamp.light != nullptr;
  if (has_light) {
    api_.draw_light(lamp.light);
  }
}

}  // namespace multiverse::rtx
