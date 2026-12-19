// Copyright 2026 gta-multiverse authors.
//
// Keeps the guest's sound on whichever device Windows plays to by default.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_AUDIO_DEVICE_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_AUDIO_DEVICE_H_

#include <AL/alc.h>

namespace multiverse_guest {

// Call every step. Moves `context`'s device when the default has changed, and
// says whether it did.
bool FollowDefaultAudioDevice(ALCcontext* context);

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_AUDIO_DEVICE_H_
