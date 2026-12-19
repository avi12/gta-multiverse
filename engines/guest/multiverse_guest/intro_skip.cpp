// Copyright 2026 gta-multiverse authors.
//
// Decides what to press to get past the opening cutscenes, and when the player
// is in control.

#ifdef MULTIVERSE_GUEST

#include "multiverse_guest/intro_skip.h"

#define WITHWINDOWS
#include "common.h"
#include "crossplatform.h"

#include <cstring>

#include "Camera.h"
#include "CutsceneMgr.h"
#include "Pad.h"
#include "PlayerPed.h"
#include "World.h"

namespace multiverse_guest {
namespace {

// Enter is held for the first half of each period, so it is "just pressed"
// once per period.
constexpr int kTapPeriodFrames = 8;
// The script hands over control for a moment between cutscenes; only a
// longer stretch counts as the end of the intro.
constexpr int kFreeFramesNeeded = 60;

bool PlayerIsFree() {
  return FindPlayerPed() != nullptr && !CCutsceneMgr::IsRunning() &&
         !CCutsceneMgr::IsCutsceneProcessing() && !TheCamera.m_WideScreenOn &&
         CPad::GetPad(0)->DisablePlayerControls == PLAYERCONTROL_ENABLED &&
         TheCamera.GetScreenFadeStatus() == FADE_0;
}

}  // namespace

void IntroSkip::Reset() {
  std::memset(&input_, 0, sizeof(input_));
  input_.has_focus = 1;
  frame_ = 0;
  free_frames_ = 0;
  is_finished_ = false;
}

const multiverse::InputFrame* IntroSkip::NextInput() {
  if (is_finished_) {
    return nullptr;
  }
  free_frames_ = PlayerIsFree() ? free_frames_ + 1 : 0;
  const bool is_intro_over = free_frames_ >= kFreeFramesNeeded;
  if (is_intro_over) {
    is_finished_ = true;
    return nullptr;
  }
  input_.key_down[VK_RETURN] =
      free_frames_ == 0 && frame_ % kTapPeriodFrames < kTapPeriodFrames / 2 ? 1
                                                                            : 0;
  ++frame_;
  return &input_;
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
