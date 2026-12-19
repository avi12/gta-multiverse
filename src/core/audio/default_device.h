// Which device Windows plays to by default.

#ifndef GTA_MULTIVERSE_SRC_CORE_AUDIO_DEFAULT_DEVICE_H_
#define GTA_MULTIVERSE_SRC_CORE_AUDIO_DEFAULT_DEVICE_H_

#include <string>

namespace multiverse::core {

// The default playback device's id, or empty when it cannot be read.
std::wstring DefaultPlaybackDevice();

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_AUDIO_DEFAULT_DEVICE_H_
