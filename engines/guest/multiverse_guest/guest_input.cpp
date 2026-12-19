// Copyright 2026 gta-multiverse authors.
//
// Turns changes in the host's input frame into the engine's key events.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include <cstring>

#include "multiverse_guest/guest_input.h"

namespace multiverse_guest {
namespace {

// Bit 24 of a WM_KEYDOWN lParam: the key is on the extended block.
constexpr UINT kExtendedKeyFlag = 0x1000000;
// DirectInput's mark for a held mouse button.
constexpr BYTE kButtonHeld = 0x80;

struct InputState {
  uint8_t held[multiverse::kKeyCount];
  multiverse::InputFrame frame;
  bool has_frame;
};

InputState& State() {
  static InputState state;
  return state;
}

bool IsExtendedKey(UINT virtual_key) {
  switch (virtual_key) {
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
bool Translate(UINT virtual_key, RsKeyCodes* code) {
  switch (virtual_key) {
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
      virtual_key = VK_CONTROL;
      break;
    case VK_LMENU:
    case VK_RMENU:
      virtual_key = VK_MENU;
      break;
    default:
      break;
  }
  const UINT scan = MapVirtualKeyA(virtual_key, MAPVK_VK_TO_VSC);
  const UINT flag =
      (scan << 16) | (IsExtendedKey(virtual_key) ? kExtendedKeyFlag : 0);
  return _InputTranslateKey(code, flag, virtual_key) != FALSE;
}

void SendKey(UINT virtual_key, bool is_down) {
  RsKeyCodes code = rsNULL;
  if (Translate(virtual_key, &code)) {
    RsKeyboardEventHandler(is_down ? rsKEYDOWN : rsKEYUP, &code);
  }
}

}  // namespace

void ApplyInputFrame(const multiverse::InputFrame* input) {
  InputState& state = State();
  const bool has_focus = input != nullptr && input->has_focus != 0;
  for (int i_key = 1; i_key < multiverse::kKeyCount; ++i_key) {
    const uint8_t down = has_focus && input->key_down[i_key] != 0 ? 1 : 0;
    const bool has_changed = down != state.held[i_key];
    if (has_changed) {
      state.held[i_key] = down;
      SendKey(static_cast<UINT>(i_key), down != 0);
    }
  }
  state.has_frame = has_focus;
  if (has_focus) {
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
  mouse->rgbButtons[0] =
      (buttons & multiverse::kMouseLeft) ? multiverse_guest::kButtonHeld : 0;
  mouse->rgbButtons[1] =
      (buttons & multiverse::kMouseRight) ? multiverse_guest::kButtonHeld : 0;
  mouse->rgbButtons[2] =
      (buttons & multiverse::kMouseMiddle) ? multiverse_guest::kButtonHeld : 0;
  return true;
}

#endif  // MULTIVERSE_GUEST
