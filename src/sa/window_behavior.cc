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
constexpr DWORD kWindowStyle =
    WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE;
constexpr int kOffscreenOrigin = -4000;
constexpr DWORD kOffscreenExStyle = WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;

WindowOptions window_options;
HWND game_window = nullptr;

core::Address original_set_window_pos = 0;
core::Address original_show_window = 0;

using SetWindowPosFn = decltype(&SetWindowPos);
using ShowWindowFn = decltype(&ShowWindow);

BOOL CALLBACK FindGameWindow(HWND window, LPARAM found) {
  wchar_t class_name[64] = {};
  GetClassNameW(window, class_name, static_cast<int>(std::size(class_name)));
  if (wcscmp(class_name, kGameWindowClass) != 0) return TRUE;
  *reinterpret_cast<HWND*>(found) = window;
  return FALSE;
}

// The window exists before this runs (and, with the dinput8 loader, before
// plugins load), so restyle it in place: a normal
// fixed-size window (or an off-screen tool window for tests), never
// activated.
void ShapeGameWindow() {
  EnumThreadWindows(GetCurrentThreadId(), &FindGameWindow,
                    reinterpret_cast<LPARAM>(&game_window));
  if (game_window == nullptr) {
    core::Log("window: game window not found");
    return;
  }
  DWORD ex_style = static_cast<DWORD>(GetWindowLongW(game_window, GWL_EXSTYLE));
  ex_style &= ~WS_EX_TOPMOST;
  RECT current = {};
  GetWindowRect(game_window, &current);
  int x = current.left;
  int y = current.top;
  if (window_options.offscreen) {
    ex_style |= kOffscreenExStyle;
    x = kOffscreenOrigin;
    y = kOffscreenOrigin;
  }
  SetWindowLongW(game_window, GWL_STYLE, static_cast<LONG>(kWindowStyle));
  SetWindowLongW(game_window, GWL_EXSTYLE, static_cast<LONG>(ex_style));
  RECT rect = {0, 0, window_options.width, window_options.height};
  AdjustWindowRectEx(&rect, kWindowStyle, FALSE, ex_style);
  reinterpret_cast<SetWindowPosFn>(original_set_window_pos)(
      game_window, HWND_NOTOPMOST, x, y, rect.right - rect.left,
      rect.bottom - rect.top, SWP_NOACTIVATE | SWP_FRAMECHANGED);
  *reinterpret_cast<int*>(address::kRsGlobalWidth) = window_options.width;
  *reinterpret_cast<int*>(address::kRsGlobalHeight) = window_options.height;
  core::Log("window: %dx%d client at %d,%d%s", window_options.width,
            window_options.height, x, y,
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
  if (window == game_window && command != SW_HIDE && command != SW_MINIMIZE &&
      command != SW_SHOWMINNOACTIVE) {
    command = SW_SHOWNOACTIVATE;
  }
  return reinterpret_cast<ShowWindowFn>(original_show_window)(window, command);
}

BOOL WINAPI KeepForeground(HWND /*window*/) { return TRUE; }
HWND WINAPI KeepFocus(HWND /*window*/) { return GetFocus(); }
BOOL WINAPI KeepCursorPos(int /*x*/, int /*y*/) { return TRUE; }
BOOL WINAPI KeepCursorFree(const RECT* /*rect*/) { return TRUE; }

}  // namespace

bool InstallPoliteWindow(const WindowOptions& options) {
  window_options = options;
  core::Address unused = 0;
  bool ok = core::ReplaceImport("SetWindowPos", address::kImportSetWindowPos,
                                &SetGameWindowPos, &original_set_window_pos);
  ok &= core::ReplaceImport("ShowWindow", address::kImportShowWindow,
                            &ShowGameWindow, &original_show_window);
  ok &= core::ReplaceImport("SetForegroundWindow",
                            address::kImportSetForegroundWindow,
                            &KeepForeground, &unused);
  ok &= core::ReplaceImport("SetFocus", address::kImportSetFocus, &KeepFocus,
                            &unused);
  ok &= core::ReplaceImport("SetCursorPos", address::kImportSetCursorPos,
                            &KeepCursorPos, &unused);
  ok &= core::ReplaceImport("ClipCursor", address::kImportClipCursor,
                            &KeepCursorFree, &unused);
  // Restyle once the window exists; the import hooks then keep it so.
  ok &= RunOnceWindowExists(&ShapeGameWindow);
  return ok;
}

}  // namespace multiverse::sa
