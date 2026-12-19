// Copyright 2026 gta-multiverse authors.
//
// Asks Windows once a second for the default playback device, and reopens
// OpenAL's on it when that changes, keeping every sound that is playing.
// Built as C++20, like exit_door.cpp.

#ifdef MULTIVERSE_GUEST

#include "multiverse_guest/audio_device.h"

#include <mmdeviceapi.h>
#include <objbase.h>

#include <AL/alext.h>

#include <cwchar>

#include "core/memory/memory.h"

namespace multiverse_guest {
namespace {

constexpr ULONGLONG kCheckMilliseconds = 1000;
constexpr size_t kIdSize = 256;

// Empty on failure.
void DefaultDeviceId(wchar_t (&id)[kIdSize]) {
  id[0] = L'\0';
  IMMDeviceEnumerator* devices = nullptr;
  const HRESULT created =
      CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                       IID_PPV_ARGS(&devices));
  const bool is_without_com = created == CO_E_NOTINITIALIZED;
  if (is_without_com) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);  // Ready next time.
  }
  if (FAILED(created)) {
    return;
  }
  IMMDevice* device = nullptr;
  if (SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device))) {
    LPWSTR name = nullptr;
    if (SUCCEEDED(device->GetId(&name))) {
      wcsncpy_s(id, name, _TRUNCATE);
      CoTaskMemFree(name);
    }
    device->Release();
  }
  devices->Release();
}

}  // namespace

bool FollowDefaultAudioDevice(ALCcontext* context) {
  static ULONGLONG last_check = 0;
  static wchar_t followed[kIdSize] = {};
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now - last_check < kCheckMilliseconds;
  const bool is_skipped = is_too_soon || context == nullptr;
  if (is_skipped) {
    return false;
  }
  last_check = now;
  wchar_t current[kIdSize];
  DefaultDeviceId(current);
  const bool is_unchanged =
      current[0] == L'\0' || wcscmp(current, followed) == 0;
  if (is_unchanged) {
    return false;
  }
  ALCdevice* device = alcGetContextsDevice(context);
  const auto reopen = multiverse::core::FromAddress<LPALCREOPENDEVICESOFT>(
      multiverse::core::AddressOf(
          alcGetProcAddress(device, "alcReopenDeviceSOFT")));
  // A null name is the default device.
  const bool is_moved =
      reopen != nullptr && reopen(device, nullptr, nullptr) != ALC_FALSE;
  if (is_moved) {
    wcscpy_s(followed, current);
  }
  return is_moved;
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
