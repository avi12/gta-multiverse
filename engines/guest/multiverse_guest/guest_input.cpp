// Copyright 2026 gta-multiverse authors.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include <cstring>

#include "multiverse_guest/guest_input.h"

BOOL _InputTranslateKey(RsKeyCodes* rs, UINT flag, UINT key);

namespace multiverse_guest {
namespace {

// Bit 24 of a WM_KEYDOWN lParam: the key is on the extended block.
constexpr UINT kExtendedKeyFlag = 0x1000000;

struct InputState {
  uint8_t held[multiverse::kKeyCount];
  multiverse::InputFrame frame;
  bool has_frame;
};

InputState& State() {
  static InputState state;
  return state;
}

bool IsExtendedKey(UINT vk) {
  switch (vk) {
    case VK_INSERT:
    case VK_DELETE:
    case VK_HOME:
    case VK_END:
    case VK_PRIOR:
    case VK_NEXT:
    case VK_LEFT:
    case VK_RIGHT:
    case VK_UP:
    case VK_DOWN:
    case VK_DIVIDE:
    case VK_NUMLOCK:
    case VK_RCONTROL:
    case VK_RMENU:
      return true;
    default:
      return false;
  }
}

// The generic VK_SHIFT/VK_CONTROL/VK_MENU slots duplicate the side-specific
// ones, so only the side-specific keys are sent.
bool Translate(UINT vk, RsKeyCodes* code) {
  switch (vk) {
    case VK_SHIFT:
    case VK_CONTROL:
    case VK_MENU:
      return false;
    case VK_LSHIFT:
      *code = rsLSHIFT;
      return true;
    case VK_RSHIFT:
      *code = rsRSHIFT;
      return true;
    case VK_LCONTROL:
    case VK_RCONTROL:
      vk = VK_CONTROL;
      break;
    case VK_LMENU:
    case VK_RMENU:
      vk = VK_MENU;
      break;
    default:
      break;
  }
  UINT scan = MapVirtualKeyA(vk, MAPVK_VK_TO_VSC);
  UINT flag = (scan << 16) | (IsExtendedKey(vk) ? kExtendedKeyFlag : 0);
  return _InputTranslateKey(code, flag, vk) != FALSE;
}

void SendKey(UINT vk, bool down) {
  RsKeyCodes code = rsNULL;
  if (Translate(vk, &code)) {
    RsKeyboardEventHandler(down ? rsKEYDOWN : rsKEYUP, &code);
  }
}

}  // namespace

void ApplyInputFrame(const multiverse::InputFrame* input) {
  InputState& state = State();
  const bool focused = input != nullptr && input->has_focus != 0;
  for (int vk = 1; vk < multiverse::kKeyCount; ++vk) {
    const uint8_t down = focused && input->key_down[vk] != 0 ? 1 : 0;
    if (down != state.held[vk]) {
      state.held[vk] = down;
      SendKey(static_cast<UINT>(vk), down != 0);
    }
  }
  state.has_frame = focused;
  if (focused) {
    state.frame = *input;
  }
}

void ResetInput() {
  ApplyInputFrame(nullptr);
  std::memset(&State(), 0, sizeof(InputState));
}

}  // namespace multiverse_guest

// Called by CPad::UpdateMouse in place of DirectInput.
bool MultiverseGuestReadMouse(DIMOUSESTATE2* mouse) {
  const multiverse_guest::InputState& state = multiverse_guest::State();
  if (!state.has_frame) {
    return false;
  }
  std::memset(mouse, 0, sizeof(*mouse));
  mouse->lX = state.frame.mouse_dx;
  mouse->lY = state.frame.mouse_dy;
  mouse->lZ = state.frame.wheel_delta;
  const uint8_t buttons = state.frame.mouse_buttons;
  mouse->rgbButtons[0] = (buttons & multiverse::kMouseLeft) ? 0x80 : 0;
  mouse->rgbButtons[1] = (buttons & multiverse::kMouseRight) ? 0x80 : 0;
  mouse->rgbButtons[2] = (buttons & multiverse::kMouseMiddle) ? 0x80 : 0;
  return true;
}

#endif  // MULTIVERSE_GUEST
