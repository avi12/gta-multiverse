// Hooks the window APIs to shape the game window and leave focus alone.

#include "sa/window/window_behavior.h"

#include <windows.h>

#include <iterator>

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "core/monitor.h"
#include "sa/addresses.h"
#include "sa/hooks/startup.h"
#include "sa/window/camera_size.h"

namespace multiverse::sa {
namespace {

constexpr wchar_t kGameWindowClass[] = L"Grand theft auto San Andreas";
constexpr DWORD kBorderlessStyle = WS_POPUP | WS_VISIBLE;
constexpr DWORD kFramedStyle =
    WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
constexpr DWORD kOffscreenExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
// Gap between the off-screen window and the nearest monitor.
constexpr int kOffscreenMargin = 1000;

WindowOptions window_options;
HWND game_window = nullptr;

core::Address original_set_window_pos = 0;
core::Address original_show_window = 0;
core::Address original_set_foreground_window = 0;
core::Address original_set_focus = 0;
core::Address original_set_cursor_pos = 0;
core::Address original_clip_cursor = 0;

using SetWindowPosFn = decltype(&SetWindowPos);
using ShowWindowFn = decltype(&ShowWindow);
using SetForegroundWindowFn = decltype(&SetForegroundWindow);
using SetFocusFn = decltype(&SetFocus);
using SetCursorPosFn = decltype(&SetCursorPos);
using ClipCursorFn = decltype(&ClipCursor);

BOOL CALLBACK FindGameWindow(HWND window, LPARAM found) {
  wchar_t class_name[64] = {};
  GetClassNameW(window, class_name, static_cast<int>(std::size(class_name)));
  const bool is_other_window = wcscmp(class_name, kGameWindowClass) != 0;
  if (is_other_window) {
    return TRUE;
  }
  *core::FromAddress<HWND*>(static_cast<core::Address>(found)) = window;
  return FALSE;
}

// The window the user is working in is ours: the game may move the cursor.
bool GameWindowInFront() {
  return game_window != nullptr && GetForegroundWindow() == game_window;
}

// Where the window goes: over the primary monitor, or (tests) left of and
// above every monitor.
POINT WindowOrigin(const RECT& monitor, const RECT& frame) {
  if (window_options.is_offscreen) {
    return {GetSystemMetrics(SM_XVIRTUALSCREEN) - kOffscreenMargin -
                (frame.right - frame.left),
            GetSystemMetrics(SM_YVIRTUALSCREEN) - kOffscreenMargin -
                (frame.bottom - frame.top)};
  }
  if (window_options.is_borderless) {
    return {monitor.left, monitor.top};
  }
  RECT current = {};
  GetWindowRect(game_window, &current);
  return {current.left, current.top};
}

// The window exists before this runs (and, with the dinput8 loader, before
// plugins load), so restyle it in place.
void ShapeGameWindow() {
  EnumThreadWindows(GetCurrentThreadId(), &FindGameWindow,
                    static_cast<LPARAM>(core::AddressOf(&game_window)));
  if (!game_window) {
    core::Log("window: game window not found");
    return;
  }
  const RECT monitor = core::PrimaryMonitor().bounds;
  const int width = window_options.width > 0 ? window_options.width
                                             : monitor.right - monitor.left;
  const int height = window_options.height > 0 ? window_options.height
                                               : monitor.bottom - monitor.top;
  const DWORD style =
      window_options.is_borderless ? kBorderlessStyle : kFramedStyle;
  DWORD ex_style = static_cast<DWORD>(GetWindowLongW(game_window, GWL_EXSTYLE));
  ex_style &= ~WS_EX_TOPMOST;
  if (window_options.is_offscreen) {
    ex_style |= kOffscreenExStyle;
  }
  SetWindowLongW(game_window, GWL_STYLE, static_cast<LONG>(style));
  SetWindowLongW(game_window, GWL_EXSTYLE, static_cast<LONG>(ex_style));
  RECT frame = {0, 0, width, height};
  AdjustWindowRectEx(&frame, style, FALSE, ex_style);
  const POINT origin = WindowOrigin(monitor, frame);
  const UINT activate = window_options.is_offscreen ? SWP_NOACTIVATE : 0;
  core::FromAddress<SetWindowPosFn>(original_set_window_pos)(
      game_window, HWND_NOTOPMOST, origin.x, origin.y, frame.right - frame.left,
      frame.bottom - frame.top, activate | SWP_FRAMECHANGED);
  // The windowed video mode renders at RsGlobal's size (640x480 at start).
  *core::FromAddress<int*>(address::kRsGlobalWidth) = width;
  *core::FromAddress<int*>(address::kRsGlobalHeight) = height;
  KeepCameraSized(width, height);
  core::Log("window: %s %dx%d at %d,%d%s",
            window_options.is_borderless ? "borderless" : "framed", width,
            height, origin.x, origin.y,
            window_options.is_offscreen ? " (off-screen)" : "");
}

BOOL WINAPI SetGameWindowPos(HWND window, HWND insert_after, int x, int y,
                             int width, int height, UINT flags) {
  const bool is_game_window = window == game_window;
  if (is_game_window) {
    // Keep our size, place and z-order; never activate.
    flags |= SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE;
  }
  return core::FromAddress<SetWindowPosFn>(original_set_window_pos)(
      window, insert_after, x, y, width, height, flags);
}

BOOL WINAPI ShowGameWindow(HWND window, int command) {
  const bool should_show_inactive =
      window_options.is_offscreen && window == game_window &&
      command != SW_HIDE && command != SW_MINIMIZE &&
      command != SW_SHOWMINNOACTIVE;
  if (should_show_inactive) {
    command = SW_SHOWNOACTIVATE;
  }
  return core::FromAddress<ShowWindowFn>(original_show_window)(window, command);
}

// Test runs never take focus; a normal run behaves like the game.
BOOL WINAPI SetGameForeground(HWND window) {
  if (window_options.is_offscreen) {
    return TRUE;
  }
  return core::FromAddress<SetForegroundWindowFn>(
      original_set_foreground_window)(window);
}

HWND WINAPI SetGameFocus(HWND window) {
  if (window_options.is_offscreen) {
    return GetFocus();
  }
  return core::FromAddress<SetFocusFn>(original_set_focus)(window);
}

// The game centres and confines the cursor for mouse look; only while it is
// the window in front, never while the user works elsewhere.
BOOL WINAPI SetGameCursorPos(int x, int y) {
  if (!GameWindowInFront()) {
    return TRUE;
  }
  return core::FromAddress<SetCursorPosFn>(original_set_cursor_pos)(x, y);
}

BOOL WINAPI ClipGameCursor(const RECT* rect) {
  const bool is_stray_clip = rect != nullptr && !GameWindowInFront();
  if (is_stray_clip) {
    return TRUE;
  }
  return core::FromAddress<ClipCursorFn>(original_clip_cursor)(rect);
}

}  // namespace

bool InstallWindowBehavior(const WindowOptions& options) {
  window_options = options;
  bool is_installed =
      core::ReplaceImport("SetWindowPos", address::kImportSetWindowPos,
                          &SetGameWindowPos, &original_set_window_pos);
  is_installed &= core::ReplaceImport("ShowWindow", address::kImportShowWindow,
                                      &ShowGameWindow, &original_show_window);
  is_installed &= core::ReplaceImport(
      "SetForegroundWindow", address::kImportSetForegroundWindow,
      &SetGameForeground, &original_set_foreground_window);
  is_installed &= core::ReplaceImport("SetFocus", address::kImportSetFocus,
                                      &SetGameFocus, &original_set_focus);
  is_installed &=
      core::ReplaceImport("SetCursorPos", address::kImportSetCursorPos,
                          &SetGameCursorPos, &original_set_cursor_pos);
  is_installed &= core::ReplaceImport("ClipCursor", address::kImportClipCursor,
                                      &ClipGameCursor, &original_clip_cursor);
  // Restyle once the window exists; the import hooks then keep it so.
  is_installed &= RunOnceWindowExists(&ShapeGameWindow);
  return is_installed;
}

}  // namespace multiverse::sa
