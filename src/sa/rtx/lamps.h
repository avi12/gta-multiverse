// Street lamps, headlights and other night lights: the game marks each with a
// corona sprite, so every corona becomes a small sphere light after dark.

#ifndef GTA_MULTIVERSE_SRC_SA_RTX_LAMPS_H_
#define GTA_MULTIVERSE_SRC_SA_RTX_LAMPS_H_

#include <array>
#include <cstddef>

#include "sa/addresses.h"
#include "sa/rtx/remix_abi.h"
#include "sa/rtx/settings.h"

namespace multiverse::rtx {

class Lamps {
 public:
  explicit Lamps(const RemixInterface& api) : api_(api) {
  }
  ~Lamps();
  Lamps(const Lamps&) = delete;
  Lamps& operator=(const Lamps&) = delete;
  Lamps(Lamps&&) = delete;
  Lamps& operator=(Lamps&&) = delete;

  // `darkness` runs from 0 (day, no lamps) to 1.
  void Draw(const Settings& settings, float darkness);

 private:
  // Position, colour and size, rounded so that only a visible change rebuilds
  // a light.
  static constexpr int kKeySize = 7;
  struct Lamp {
    LightHandle light = nullptr;
    std::array<int, kKeySize> key = {};
  };

  void Put(const Settings& settings, float darkness, std::size_t i_lamp);
  void Remove(Lamp& lamp) const;

  const RemixInterface& api_;
  std::array<Lamp, sa::address::kCoronaCount> lamps_ = {};
};

}  // namespace multiverse::rtx

#endif  // GTA_MULTIVERSE_SRC_SA_RTX_LAMPS_H_
