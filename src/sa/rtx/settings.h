// scripts\multiverse_rtx.ini: Remix options and lighting tunables, read again
// whenever the file changes.

#ifndef GTA_MULTIVERSE_SRC_SA_RTX_SETTINGS_H_
#define GTA_MULTIVERSE_SRC_SA_RTX_SETTINGS_H_

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace multiverse::rtx {

inline constexpr float kDefaultSun = 6.0f;
inline constexpr float kDefaultMoon = 0.15f;
inline constexpr float kDefaultLamp = 20.0f;
inline constexpr float kDefaultSunAngle = 1.0f;
inline constexpr float kDefaultLampRadius = 0.15f;

struct Settings {
  // [Options]: any rtx.* option, handed to Remix as written.
  std::vector<std::pair<std::string, std::string>> options;
  // [Lights]: brightness of each kind of light; zero turns it off.
  float sun = kDefaultSun;
  float moon = kDefaultMoon;
  float lamp = kDefaultLamp;
  float sun_angle_degrees = kDefaultSunAngle;
  float lamp_radius = kDefaultLampRadius;
};

Settings LoadSettings(const std::filesystem::path& file);

}  // namespace multiverse::rtx

#endif  // GTA_MULTIVERSE_SRC_SA_RTX_SETTINGS_H_
