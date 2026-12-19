// Copyright 2026 gta-multiverse authors.
//
// Gets a freshly booted guest past its opening cutscenes without a menu or a
// player at the keyboard: it taps Enter, which skips each one.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_INTRO_SKIP_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_INTRO_SKIP_H_

#include "engine_api/engine_api.h"

namespace multiverse_guest {

class IntroSkip {
 public:
  // Starts over, for a new boot.
  void Reset();

  // Call once per frame before input is applied. Returns the input to feed
  // the guest while the intro runs, or nullptr once the player is in control.
  const multiverse::InputFrame* NextInput();

  bool IsFinished() const {
    return is_finished_;
  }

 private:
  multiverse::InputFrame input_;
  int frame_;
  int free_frames_;
  bool is_finished_;
};

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_INTRO_SKIP_H_
