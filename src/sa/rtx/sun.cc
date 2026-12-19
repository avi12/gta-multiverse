// A distant light along the game's own vector to the sun.

#include "sa/rtx/sun.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/geometry.h"
#include "core/memory/memory.h"
#include "sa/addresses.h"

namespace multiverse::rtx {
namespace {

// Height of the sun vector over which its light fades in.
constexpr float kSunsetHeight = -0.02f;
constexpr float kFullDayHeight = 0.25f;
constexpr float kCloudDimming = 0.75f;
// The moon's direction and tint, and the sun's tint at the horizon and high up.
constexpr core::Vector3 kMoon = {.x = -0.4f, .y = 0.3f, .z = 0.85f};
constexpr float kMoonTint[3] = {0.45f, 0.6f, 1.0f};
constexpr float kLowSunTint[3] = {1.0f, 0.55f, 0.3f};
constexpr float kHighSunTint[3] = {1.0f, 0.93f, 0.82f};
constexpr float kRounding = 64.0f;
// The smoothstep polynomial 3t^2 - 2t^3.
constexpr float kSmoothCubic = 3.0f;
constexpr float kSmoothSquare = 2.0f;
constexpr std::uint64_t kSunHash = 0x5341'0000'0000'0001;

float Smooth(float from, float to, float value) {
  const float part = std::clamp((value - from) / (to - from), 0.0f, 1.0f);
  return part * part * (kSmoothCubic - kSmoothSquare * part);
}

template <typename Value>
Value Read(core::Address address) {
  return *core::FromAddress<const Value*>(address);
}

int Rounded(float value) {
  return static_cast<int>(std::lround(value * kRounding));
}

}  // namespace

Sun::~Sun() {
  Remove();
}

void Sun::Remove() {
  const bool has_light = light_ != nullptr;
  if (has_light) {
    api_.destroy_light(light_);
    light_ = nullptr;
  }
}

void Sun::Draw(const Settings& settings) {
  Update(settings);
  const bool has_light = light_ != nullptr;
  if (has_light) {
    api_.draw_light(light_);
  }
}

void Sun::Update(const Settings& settings) {
  const int stored = Read<int>(sa::address::kTimeCycleStoredValue) & 0xF;
  const auto to_sun = Read<core::Vector3>(sa::address::kVectorToSun +
                                          static_cast<std::size_t>(stored) *
                                              sizeof(core::Vector3));
  const float day = Smooth(kSunsetHeight, kFullDayHeight, to_sun.z);
  darkness_ = 1.0f - day;
  const float clouds =
      std::clamp(Read<float>(sa::address::kWeatherCloudCoverage) +
                     Read<float>(sa::address::kWeatherFoggyness),
                 0.0f, 1.0f);
  const float clear = 1.0f - kCloudDimming * clouds;

  // By day the sun, warmer near the horizon; by night a bluish moon.
  const bool is_day = day > 0.0f;
  core::Vector3 towards = kMoon;
  float radiance[3] = {};
  if (is_day) {
    towards = to_sun;
  }
  for (int i_channel = 0; i_channel < 3; ++i_channel) {
    radiance[i_channel] = is_day ? settings.sun * day * clear *
                                       std::lerp(kLowSunTint[i_channel],
                                                 kHighSunTint[i_channel], day)
                                 : settings.moon * kMoonTint[i_channel];
  }
  const float length = core::Length(towards);
  const bool is_degenerate = length <= 0.0f;
  if (is_degenerate) {
    return;
  }
  const Key key = {Rounded(towards.x),
                   Rounded(towards.y),
                   Rounded(towards.z),
                   Rounded(radiance[0]),
                   Rounded(radiance[1]),
                   Rounded(radiance[2]),
                   Rounded(settings.sun_angle_degrees)};
  const bool is_current = light_ != nullptr && key == key_;
  if (is_current) {
    return;
  }
  key_ = key;
  const DistantLightInfo distant = {
      .type = StructType::kDistantLight,
      .next = nullptr,
      .direction = {-towards.x / length, -towards.y / length,
                    -towards.z / length},
      .angular_diameter_degrees = settings.sun_angle_degrees,
      .volumetric_scale = 1.0f};
  const LightInfo light = {.type = StructType::kLight,
                           .next = &distant,
                           .hash = kSunHash,
                           .radiance = {radiance[0], radiance[1], radiance[2]}};
  Remove();
  api_.create_light(&light, &light_);
}

}  // namespace multiverse::rtx
