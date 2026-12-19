// dsoal-aldrv.dll: stands between DSOAL (San Andreas' DirectSound) and the
// OpenAL it plays through, only to note the devices DSOAL opens and move them
// when Windows' default changes. Every other export is forwarded to
// dsoal_openal.dll, the OpenAL Soft that DSOAL ships (see CMakeLists.txt).

#include <windows.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "core/audio/default_device.h"
#include "core/files/log.h"
#include "core/memory/memory.h"
#include "openal_forwards.h"

namespace {

constexpr wchar_t kOpenAl[] = L"dsoal_openal.dll";
constexpr DWORD kCheckMilliseconds = 1000;
constexpr wchar_t kLog[] = L"scripts\\multiverse_portals.log";

struct ALCdevice;
using OpenDeviceFn = ALCdevice*(__cdecl*)(const char*);
using CloseDeviceFn = char(__cdecl*)(ALCdevice*);
using ReopenDeviceFn = char(__cdecl*)(ALCdevice*, const char*, const int*);
using GetProcAddressFn = void*(__cdecl*)(ALCdevice*, const char*);

template <typename Function>
Function Real(const char* name) {
  // Found beside this DLL, which the loader has already searched.
  static const HMODULE kModule = LoadLibraryW(kOpenAl);
  return multiverse::core::FunctionFrom<Function>(
      GetProcAddress(kModule, name));
}

struct Devices {
  std::mutex mutex;
  std::vector<ALCdevice*> open;
};

Devices& Opened() {
  static Devices devices;
  return devices;
}

// Appends to the portals' log beside the game, where the watcher reads.
void OpenLog() {
  std::array<wchar_t, MAX_PATH> game = {};
  GetModuleFileNameW(nullptr, game.data(), static_cast<DWORD>(game.size()));
  multiverse::core::AppendLog(std::filesystem::path(game.data()).parent_path() /
                              kLog);
}

// DSOAL's OpenAL does not export the extension by name; OpenAL hands it out.
ReopenDeviceFn FindReopen() {
  const auto lookup = Real<GetProcAddressFn>("alcGetProcAddress");
  void* const reopen = lookup(nullptr, "alcReopenDeviceSOFT");
  return multiverse::core::FromAddress<ReopenDeviceFn>(
      multiverse::core::AddressOf(reopen));
}

// Moves every open device to the default one. False if any stayed behind.
bool MoveAll(ReopenDeviceFn reopen) {
  const std::scoped_lock lock(Opened().mutex);
  std::size_t stuck = 0;
  for (ALCdevice* const device : Opened().open) {
    const bool is_moved = reopen(device, nullptr, nullptr) != 0;  // Default.
    stuck += is_moved ? 0 : 1;
  }
  multiverse::core::Log("audio: moved San Andreas' sound, %zu of %zu stuck",
                        stuck, Opened().open.size());
  return stuck == 0;
}

void FollowDefault() {
  OpenLog();
  const auto reopen = FindReopen();
  if (!reopen) {
    multiverse::core::Log("audio: this OpenAL cannot move a device");
    return;
  }
  std::wstring followed = multiverse::core::DefaultPlaybackDevice();
  while (true) {
    Sleep(kCheckMilliseconds);
    const std::wstring current = multiverse::core::DefaultPlaybackDevice();
    const bool is_unchanged = current.empty() || current == followed;
    if (is_unchanged) {
      continue;
    }
    // A device that has only just appeared may refuse, so try again until all
    // have moved.
    if (MoveAll(reopen)) {
      followed = current;
    }
  }
}

}  // namespace

extern "C" {

#pragma comment(linker, "/export:alcOpenDevice=_MultiverseAlcOpenDevice")
#pragma comment(linker, "/export:alcCloseDevice=_MultiverseAlcCloseDevice")

ALCdevice* __cdecl MultiverseAlcOpenDevice(const char* name) {
  ALCdevice* const device = Real<OpenDeviceFn>("alcOpenDevice")(name);
  if (device) {
    static std::once_flag started;
    std::call_once(started, [] {
      std::thread(&FollowDefault).detach();
    });
    const std::scoped_lock lock(Opened().mutex);
    Opened().open.push_back(device);
  }
  return device;
}

char __cdecl MultiverseAlcCloseDevice(ALCdevice* device) {
  {
    const std::scoped_lock lock(Opened().mutex);
    std::erase(Opened().open, device);
  }
  return Real<CloseDeviceFn>("alcCloseDevice")(device);
}

}  // extern "C"
