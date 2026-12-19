// Subclasses the game window to swallow Escape.

#include "sa/input/escape_guard.h"

#include <commctrl.h>

namespace multiverse::sa {
namespace {

constexpr UINT_PTR kSubclassId = 1;

LRESULT CALLBACK SwallowEscape(HWND window, UINT message, WPARAM w_param,
                               LPARAM l_param, UINT_PTR /*id*/,
                               DWORD_PTR /*data*/) {
  const bool is_key = message == WM_KEYDOWN || message == WM_KEYUP;
  const bool is_escape = is_key && w_param == VK_ESCAPE;
  if (is_escape) {
    return 0;
  }
  return DefSubclassProc(window, message, w_param, l_param);
}

// Removes the subclass before the code it points to goes away.
class Guard {
 public:
  Guard() = default;
  Guard(const Guard&) = delete;
  Guard& operator=(const Guard&) = delete;
  Guard(Guard&&) = delete;
  Guard& operator=(Guard&&) = delete;
  ~Guard() {
    Set(nullptr);
  }

  // Guards `window`, or nothing when it is null.
  void Set(HWND window) {
    const bool is_unchanged = window == window_;
    if (is_unchanged) {
      return;
    }
    if (window_) {
      RemoveWindowSubclass(window_, &SwallowEscape, kSubclassId);
    }
    window_ = window;
    if (window_) {
      SetWindowSubclass(window_, &SwallowEscape, kSubclassId, 0);
    }
  }

 private:
  HWND window_ = nullptr;
};

}  // namespace

void GuardEscape(HWND window, bool should_guard) {
  static Guard guard;
  guard.Set(should_guard ? window : nullptr);
}

}  // namespace multiverse::sa
