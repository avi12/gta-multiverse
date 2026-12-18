#include "sa/window_behavior.h"

#include <windows.h>

#include <iterator>

#include "core/log.h"
#include "core/patch.h"
#include "sa/addresses.h"
#include "sa/startup.h"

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
  if (wcscmp(class_name, kGameWindowClass) != 0) return TRUE;
  *reinterpret_cast<HWND*>(found) = window;
  return FALSE;
}

// The window the user is working in is ours: the game may move the cursor.
bool GameWindowInFront() {
  return game_window != nullptr && GetForegroundWindow() == game_window;
}

RECT PrimaryMonitorRect() {
  MONITORINFO info = {.cbSize = sizeof(MONITORINFO)};
  GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &info);
  return info.rcMonitor;
}

// Where the window goes: over the primary monitor, or (tests) left of and
// above every monitor.
POINT WindowOrigin(const RECT& monitor, const RECT& frame) {
  if (window_options.offscreen) {
    return {GetSystemMetrics(SM_XVIRTUALSCREEN) - kOffscreenMargin -
                (frame.right - frame.left),
            GetSystemMetrics(SM_YVIRTUALSCREEN) - kOffscreenMargin -
                (frame.bottom - frame.top)};
  }
  if (window_options.borderless) return {monitor.left, monitor.top};
  RECT current = {};
  GetWindowRect(game_window, &current);
  return {current.left, current.top};
}

// The window exists before this runs (and, with the dinput8 loader, before
// plugins load), so restyle it in place.
void ShapeGameWindow() {
  EnumThreadWindows(GetCurrentThreadId(), &FindGameWindow,
                    reinterpret_cast<LPARAM>(&game_window));
  if (game_window == nullptr) {
    core::Log("window: game window not found");
    return;
  }
  const RECT monitor = PrimaryMonitorRect();
  const int width = window_options.width > 0 ? window_options.width
                                             : monitor.right - monitor.left;
  const int height = window_options.height > 0 ? window_options.height
                                               : monitor.bottom - monitor.top;
  const DWORD style =
      window_options.borderless ? kBorderlessStyle : kFramedStyle;
  DWORD ex_style = static_cast<DWORD>(GetWindowLongW(game_window, GWL_EXSTYLE));
  ex_style &= ~WS_EX_TOPMOST;
  if (window_options.offscreen) ex_style |= kOffscreenExStyle;
  SetWindowLongW(game_window, GWL_STYLE, static_cast<LONG>(style));
  SetWindowLongW(game_window, GWL_EXSTYLE, static_cast<LONG>(ex_style));
  RECT frame = {0, 0, width, height};
  AdjustWindowRectEx(&frame, style, FALSE, ex_style);
  const POINT origin = WindowOrigin(monitor, frame);
  const UINT activate = window_options.offscreen ? SWP_NOACTIVATE : 0;
  reinterpret_cast<SetWindowPosFn>(original_set_window_pos)(
      game_window, HWND_NOTOPMOST, origin.x, origin.y, frame.right - frame.left,
      frame.bottom - frame.top, activate | SWP_FRAMECHANGED);
  // The windowed video mode renders at RsGlobal's size (640x480 at start).
  *reinterpret_cast<int*>(address::kRsGlobalWidth) = width;
  *reinterpret_cast<int*>(address::kRsGlobalHeight) = height;
  core::Log("window: %s %dx%d at %d,%d%s",
            window_options.borderless ? "borderless" : "framed", width, height,
            origin.x, origin.y,
            window_options.offscreen ? " (off-screen)" : "");
}

BOOL WINAPI SetGameWindowPos(HWND window, HWND insert_after, int x, int y,
                             int width, int height, UINT flags) {
  if (window == game_window) {
    // Keep our size, place and z-order; never activate.
    flags |= SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE;
  }
  return reinterpret_cast<SetWindowPosFn>(original_set_window_pos)(
      window, insert_after, x, y, width, height, flags);
}

BOOL WINAPI ShowGameWindow(HWND window, int command) {
  if (window_options.offscreen && window == game_window && command != SW_HIDE &&
      command != SW_MINIMIZE && command != SW_SHOWMINNOACTIVE) {
    command = SW_SHOWNOACTIVATE;
  }
  return reinterpret_cast<ShowWindowFn>(original_show_window)(window, command);
}

// Test runs never take focus; a normal run behaves like the game.
BOOL WINAPI SetGameForeground(HWND window) {
  if (window_options.offscreen) return TRUE;
  return reinterpret_cast<SetForegroundWindowFn>(
      original_set_foreground_window)(window);
}

HWND WINAPI SetGameFocus(HWND window) {
  if (window_options.offscreen) return GetFocus();
  return reinterpret_cast<SetFocusFn>(original_set_focus)(window);
}

// The game centres and confines the cursor for mouse look; only while it is
// the window in front, never while the user works elsewhere.
BOOL WINAPI SetGameCursorPos(int x, int y) {
  if (!GameWindowInFront()) return TRUE;
  return reinterpret_cast<SetCursorPosFn>(original_set_cursor_pos)(x, y);
}

BOOL WINAPI ClipGameCursor(const RECT* rect) {
  if (rect != nullptr && !GameWindowInFront()) return TRUE;
  return reinterpret_cast<ClipCursorFn>(original_clip_cursor)(rect);
}

}  // namespace

bool InstallWindowBehavior(const WindowOptions& options) {
  window_options = options;
  bool ok = core::ReplaceImport("SetWindowPos", address::kImportSetWindowPos,
                                &SetGameWindowPos, &original_set_window_pos);
  ok &= core::ReplaceImport("ShowWindow", address::kImportShowWindow,
                            &ShowGameWindow, &original_show_window);
  ok &= core::ReplaceImport(
      "SetForegroundWindow", address::kImportSetForegroundWindow,
      &SetGameForeground, &original_set_foreground_window);
  ok &= core::ReplaceImport("SetFocus", address::kImportSetFocus, &SetGameFocus,
                            &original_set_focus);
  ok &= core::ReplaceImport("SetCursorPos", address::kImportSetCursorPos,
                            &SetGameCursorPos, &original_set_cursor_pos);
  ok &= core::ReplaceImport("ClipCursor", address::kImportClipCursor,
                            &ClipGameCursor, &original_clip_cursor);
  // Restyle once the window exists; the import hooks then keep it so.
  ok &= RunOnceWindowExists(&ShapeGameWindow);
  return ok;
}

}  // namespace multiverse::sa
