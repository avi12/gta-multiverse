// Copyright 2026 gta-multiverse authors.
//
// Feeds the host's input frame into the engine: key changes become RenderWare
// skeleton key events, and the mouse is read from the frame by CPad.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_GUEST_INPUT_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_GUEST_INPUT_H_

#include "engine_api/engine_api.h"

namespace multiverse_guest {

// Sends key down/up events for every key that changed since the last frame.
// A null frame, or one without focus, releases every held key.
void ApplyInputFrame(const multiverse::InputFrame* input);

// Releases held keys and forgets the last frame.
void ResetInput();

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_GUEST_INPUT_H_
