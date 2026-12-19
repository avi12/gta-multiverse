// Unattended test runs, switched on by the MULTIVERSE_TEST environment variable:
// the window stays off-screen, sound is muted, the mouse is left alone and a new
// game starts by itself.
#include "test_mode.h"

#include <windows.h>
// windows.h has to come first.
#include <audiopolicy.h>
#include <mmdeviceapi.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <string>

#include "core/memory/memory.h"
#include "log.h"

namespace classics {
namespace {

using multiverse::core::AddressOf;
using multiverse::core::FromAddress;

constexpr int kOffScreen = -32000;

// Where one game keeps its state, for the 1.0 executables (plugin-sdk).
struct GameAddresses {
  std::uintptr_t game_state;
  std::uintptr_t is_menu_active;
};

constexpr GameAddresses kGta3 = {0x8F5838, 0x8F59D8 + 0x111};
constexpr GameAddresses kViceCity = {0x9B5F08, 0x869630 + 0x38};

// Values of the games' gGameState.
enum GameState : int {
  kInitLogoMovie = 1,
  kIntroMovie = 4,
  kInitOnce = 5,
  kFrontend = 7,
  kPlaying = 9,
};

LRESULT CALLBACK KeepWindowAway(int code, WPARAM window, LPARAM details) {
  const bool is_creating = code == HCBT_CREATEWND;
  if (is_creating) {
    const auto* created = FromAddress<const CBT_CREATEWNDW*>(
        static_cast<multiverse::core::Address>(details));
    const bool is_top_level = created->lpcs->hwndParent == nullptr;
    if (is_top_level) {
      created->lpcs->x = kOffScreen;
      created->lpcs->y = kOffScreen;
    }
  }
  // Returning non-zero refuses the activation, so focus stays with the user.
  const bool is_activating = code == HCBT_ACTIVATE;
  if (is_activating) {
    return 1;
  }

  return CallNextHookEx(nullptr, code, window, details);
}

BOOL WINAPI IgnoreSetCursorPos(int /*x*/, int /*y*/) {
  return TRUE;
}

BOOL WINAPI IgnoreClipCursor(const RECT* /*area*/) {
  return TRUE;
}

// Points the executable's import of a user32 function somewhere else.
void ReplaceImport(const char* name, multiverse::core::Address replacement) {
  const HMODULE user32 = GetModuleHandleW(L"user32.dll");
  const multiverse::core::Address original =
      AddressOf(GetProcAddress(user32, name));
  const auto base = AddressOf(GetModuleHandleW(nullptr));
  const auto* dos = FromAddress<const IMAGE_DOS_HEADER*>(base);
  const auto* headers =
      FromAddress<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
  const auto& imports =
      headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IAT];

  for (std::size_t i_slot = 0; i_slot < imports.Size / sizeof(void*);
       ++i_slot) {
    const std::size_t offset = i_slot * sizeof(void*);
    auto* slot = FromAddress<multiverse::core::Address*>(
        base + imports.VirtualAddress + offset);
    DWORD protection = 0;
    const bool is_match = *slot == original;
    if (!is_match) {
      continue;
    }

    const BOOL is_writable =
        VirtualProtect(slot, sizeof(void*), PAGE_READWRITE, &protection);
    if (is_writable) {
      *slot = replacement;
      VirtualProtect(slot, sizeof(void*), protection, &protection);
    }
  }
}

// Mutes this process's own audio session, which its sound plays on.
void Mute() {
  IMMDeviceEnumerator* devices = nullptr;
  IMMDevice* device = nullptr;
  IAudioSessionManager* sessions = nullptr;
  ISimpleAudioVolume* volume = nullptr;
  const bool is_muted =
      SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                 CLSCTX_ALL, IID_PPV_ARGS(&devices))) &&
      SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
      SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager), CLSCTX_ALL,
                                 nullptr, IID_PPV_ARGS_Helper(&sessions))) &&
      SUCCEEDED(sessions->GetSimpleAudioVolume(nullptr, FALSE, &volume)) &&
      SUCCEEDED(volume->SetMute(TRUE, nullptr));
  Log(is_muted ? "test: muted" : "test: could not mute");
}

BOOL CALLBACK KeepRunningAway(HWND window, LPARAM /*unused*/) {
  DWORD pid = 0;
  GetWindowThreadProcessId(window, &pid);
  const bool is_ours =
      pid == GetCurrentProcessId() && IsWindowVisible(window) != FALSE;
  if (is_ours) {
    SetWindowPos(window, nullptr, kOffScreen, kOffScreen, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    // The games stop drawing unless they believe they are in the foreground.
    PostMessageW(window, WM_ACTIVATEAPP, TRUE, 0);
  }

  return TRUE;
}

// Skips the intro movies and leaves the main menu, which starts a new game.
void Advance(const GameAddresses& addresses) {
  auto* state = FromAddress<volatile int*>(addresses.game_state);
  auto* is_menu_active = FromAddress<volatile bool*>(addresses.is_menu_active);
  const int current = *state;
  const bool is_in_movie = current >= kInitLogoMovie && current <= kIntroMovie;
  if (is_in_movie) {
    *state = kInitOnce;
  }
  const bool is_in_menu = current == kFrontend;
  if (is_in_menu) {
    *is_menu_active = false;
  }

  static int logged = -1;
  const bool has_moved = current != logged;
  if (has_moved) {
    logged = current;
    Log(std::format("test: game state {}", current));
  }
}

}  // namespace

bool IsTestRun() {
  return GetEnvironmentVariableW(L"MULTIVERSE_TEST", nullptr, 0) != 0;
}

void PrepareTestRun() {
  SetWindowsHookExW(WH_CBT, KeepWindowAway, nullptr, GetCurrentThreadId());
  ReplaceImport("SetCursorPos", AddressOf(&IgnoreSetCursorPos));
  ReplaceImport("ClipCursor", AddressOf(&IgnoreClipCursor));
}

void DriveTestRun() {
  const bool is_com_ready = SUCCEEDED(CoInitializeEx(nullptr, 0));
  if (is_com_ready) {
    Mute();
  }

  std::array<wchar_t, MAX_PATH> path{};
  GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
  const std::wstring name = std::filesystem::path(path.data()).stem().wstring();
  const GameAddresses& addresses =
      name.starts_with(L"gta-vc") ? kViceCity : kGta3;

  constexpr DWORD kStepMs = 250;
  while (true) {
    EnumWindows(KeepRunningAway, 0);
    Advance(addresses);
    Sleep(kStepMs);
  }
}

}  // namespace classics
