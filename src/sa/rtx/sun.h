// The sun, or at night the moon, from the game's clock and weather.

#ifndef GTA_MULTIVERSE_SRC_SA_RTX_SUN_H_
#define GTA_MULTIVERSE_SRC_SA_RTX_SUN_H_

#include <array>

#include "sa/rtx/remix_abi.h"
#include "sa/rtx/settings.h"

namespace multiverse::rtx {

class Sun {
 public:
  explicit Sun(const RemixInterface& api) : api_(api) {
  }
  ~Sun();
  Sun(const Sun&) = delete;
  Sun& operator=(const Sun&) = delete;
  Sun(Sun&&) = delete;
  Sun& operator=(Sun&&) = delete;

  // Rebuilds the light if it changed since the last frame, and draws it.
  void Draw(const Settings& settings);

  // 0 in daylight, 1 once the sun has set.
  [[nodiscard]] float Darkness() const {
    return darkness_;
  }

 private:
  // Direction, colour and size, rounded so that only a visible change
  // rebuilds the light.
  static constexpr int kKeySize = 7;
  using Key = std::array<int, kKeySize>;

  void Update(const Settings& settings);
  void Remove();

  const RemixInterface& api_;
  LightHandle light_ = nullptr;
  Key key_ = {};
  float darkness_ = 0.0f;
};

}  // namespace multiverse::rtx

#endif  // GTA_MULTIVERSE_SRC_SA_RTX_SUN_H_
