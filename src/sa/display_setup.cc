#include "sa/display_setup.h"

#include <windows.h>

#include <cstdint>

#include "core/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

constexpr std::uint8_t kNop = 0x90;
constexpr std::uint8_t kJmpShort = 0xEB;
constexpr std::uint8_t kJleShort = 0x7E;
constexpr std::uint8_t kSingleAdapterSkip = 0x4C;
constexpr std::uint32_t kNoVideoModeChosen = 0xFFFFFFFF;
// RenderWare's D3D9 driver lists the windowed mode first.
constexpr std::uint32_t kWindowedVideoMode = 0;

// The multi-adapter path uses kSelectedVideoMode, normally picked in the
// dialog; preset it to the windowed mode and never show the dialog.
bool UseWindowedMode() {
  const bool adapters = core::PatchBytes(
      "always use preset video mode", address::kSingleAdapterBranch,
      {kJleShort, kSingleAdapterSkip}, {kNop, kNop});
  const bool dialog =
      core::PatchBytes("no device dialog", address::kDeviceDialogBranch,
                       {0x75, 0x19}, {kJmpShort, 0x19});
  const bool mode =
      core::PatchDword("windowed video mode", address::kSelectedVideoMode,
                       kNoVideoModeChosen, kWindowedVideoMode);
  return adapters && dialog && mode;
}

// Treat every machine like a single-adapter one: the saved video mode (or
// 800x600) is used and the dialog never shows.
bool UseSavedFullscreenMode() {
  return core::PatchBytes("single adapter path", address::kSingleAdapterBranch,
                          {kJleShort, kSingleAdapterSkip},
                          {kJmpShort, kSingleAdapterSkip});
}

core::Address original_video_mode_list = 0;
using VideoModeListFn = char**(__cdecl*)();
using NumVideoModesFn = int(__cdecl*)();

// The menu indexes the mode list with the current mode; the windowed mode
// has no name there, which crashes Display Setup. Show the first named mode
// instead (only applied if the player picks it).
char** __cdecl MenuVideoModeList() {
  char** names = reinterpret_cast<VideoModeListFn>(original_video_mode_list)();
  auto& shown = *reinterpret_cast<int*>(address::kMenuDisplayVideoMode);
  if (names == nullptr || names[shown] != nullptr) return names;
  const int count =
      reinterpret_cast<NumVideoModesFn>(address::kRwEngineGetNumVideoModes)();
  for (int mode = 0; mode < count; ++mode) {
    if (names[mode] != nullptr) {
      shown = mode;
      break;
    }
  }
  return names;
}

bool NameWindowedModeInMenu() {
  core::Address previous = 0;
  const bool draw = core::RedirectCall(
      "menu video modes (draw)", address::kMenuDrawVideoModeListCall,
      &MenuVideoModeList, &original_video_mode_list);
  const bool change = core::RedirectCall("menu video modes (change)",
                                         address::kMenuChangeVideoModeListCall,
                                         &MenuVideoModeList, &previous);
  return draw && change;
}

// Input only counts while the game window really is the foreground window,
// so typing in other windows never reaches the game.
bool __cdecl IsGameForeground() {
  if (*reinterpret_cast<int*>(address::kForegroundApp) == 0) return false;
  DWORD owner = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &owner);
  return owner == GetCurrentProcessId();
}

bool KeepRunningUnfocused() {
  const bool input = core::ReplaceFunction(
      "input only when focused", address::kIsForegroundApp,
      {0xA1, 0x1C, 0x62, 0x8D, 0x00, 0x85, 0xC0}, &IsGameForeground);
  const bool menu = core::PatchBytes(
      "no pause menu on focus loss", address::kPauseMenuOnFocusLossCall,
      {0xE8, 0xF8, 0x3B, 0xDF, 0xFF}, {kNop, kNop, kNop, kNop, kNop});
  return input && menu;
}

}  // namespace

bool InstallDisplaySetup(const DisplayOptions& options) {
  bool mode = true;
  if (options.windowed) {
    const bool windowed = UseWindowedMode();
    mode = NameWindowedModeInMenu() && windowed;
  } else if (options.skip_device_dialog) {
    mode = UseSavedFullscreenMode();
  }
  const bool focus = !options.keep_running_unfocused || KeepRunningUnfocused();
  return mode && focus;
}

}  // namespace multiverse::sa
