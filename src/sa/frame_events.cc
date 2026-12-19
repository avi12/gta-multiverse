#include "sa/frame_events.h"

#include <vector>

#include "core/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

using GameProcessFn = void(__cdecl*)();
core::Address original_game_process = 0;

std::vector<FrameCallback>& Callbacks() {
  static std::vector<FrameCallback> callbacks;
  return callbacks;
}

void __cdecl ProcessFrame() {
  reinterpret_cast<GameProcessFn>(original_game_process)();
  for (FrameCallback callback : Callbacks()) {
    callback();
  }
}

}  // namespace

bool RunEveryFrame(FrameCallback callback) {
  if (original_game_process == 0 &&
      !core::RedirectCall("frame", address::kGameProcessCall, &ProcessFrame,
                          &original_game_process)) {
    return false;
  }
  Callbacks().push_back(callback);
  return true;
}

}  // namespace multiverse::sa
