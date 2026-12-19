// Copyright 2026 gta-multiverse authors.
//
// Asks Windows once a second for the default playback device, and reopens
// OpenAL's on it when that changes, keeping every sound that is playing.
// Built as C++20, like exit_door.cpp.

#ifdef MULTIVERSE_GUEST

#include "multiverse_guest/audio_device.h"

#include <windows.h>

#include <AL/alext.h>

#include <string>

#include "core/audio/default_device.h"
#include "core/memory/memory.h"

namespace multiverse_guest {
namespace {

constexpr ULONGLONG kCheckMilliseconds = 1000;
}  // namespace

bool FollowDefaultAudioDevice(ALCcontext* context) {
  static ULONGLONG last_check = 0;
  static std::wstring followed;
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now - last_check < kCheckMilliseconds;
  const bool is_skipped = is_too_soon || context == nullptr;
  if (is_skipped) {
    return false;
  }
  last_check = now;
  const std::wstring current = multiverse::core::DefaultPlaybackDevice();
  const bool is_unchanged = current.empty() || current == followed;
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
    followed = current;
  }
  return is_moved;
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
