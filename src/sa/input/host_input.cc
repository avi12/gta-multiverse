// Reads the game's keyboard and mouse state and freezes CJ's controls.

#include "sa/input/host_input.h"

#include <cstdint>

#include "core/memory/memory.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr int kSideButtons = 3;
constexpr std::size_t kMouseStateSize = 0x14;

// CMouseControllerState (sdk CPad.h).
struct MouseState {
  std::uint8_t left;
  std::uint8_t right;
  std::uint8_t middle;
  std::uint8_t wheel_up;
  std::uint8_t wheel_down;
  std::uint8_t side_buttons[kSideButtons];
  float wheel;
  float x;
  float y;
};
static_assert(sizeof(MouseState) == kMouseStateSize);

constexpr int kWheelNotch = 120;
// Virtual keys below this are mouse buttons, reported separately.
constexpr int kFirstKeyboardKey = VK_BACK;
constexpr SHORT kKeyHeld = static_cast<SHORT>(0x8000);

bool Flag(core::Address address) {
  return *core::FromAddress<const std::uint8_t*>(address) != 0;
}

}  // namespace

multiverse::InputFrame ReadInput(HWND window) {
  multiverse::InputFrame input = {};
  const bool is_in_background = GetForegroundWindow() != window;
  if (is_in_background) {
    return input;
  }
  input.has_focus = 1;
  for (int i_key = kFirstKeyboardKey; i_key < multiverse::kKeyCount; ++i_key) {
    const bool is_key_held = (GetAsyncKeyState(i_key) & kKeyHeld) != 0;
    if (is_key_held) {
      input.key_down[i_key] = 1;
    }
  }
  const auto& mouse =
      *core::FromAddress<const MouseState*>(address::kNewMouseState);
  const bool is_as_read = Flag(address::kMouseAxesAsRead);
  const int sign_x = !is_as_read && Flag(address::kMouseNegateX) ? -1 : 1;
  const int sign_y = !is_as_read && Flag(address::kMouseNegateY) ? -1 : 1;
  input.mouse_dx = static_cast<std::int32_t>(mouse.x) * sign_x;
  // San Andreas counts upwards, the guests (like DirectInput) downwards.
  input.mouse_dy = -static_cast<std::int32_t>(mouse.y) * sign_y;
  input.wheel_delta = (mouse.wheel_up != 0 ? kWheelNotch : 0) -
                      (mouse.wheel_down != 0 ? kWheelNotch : 0);
  input.mouse_buttons = static_cast<std::uint8_t>(
      (mouse.left != 0 ? multiverse::kMouseLeft : 0) |
      (mouse.right != 0 ? multiverse::kMouseRight : 0) |
      (mouse.middle != 0 ? multiverse::kMouseMiddle : 0));
  return input;
}

void FreezePlayer(bool is_frozen) {
  *core::FromAddress<std::uint16_t*>(address::kDisablePlayerControls) =
      is_frozen ? 1 : 0;
}

}  // namespace multiverse::sa
