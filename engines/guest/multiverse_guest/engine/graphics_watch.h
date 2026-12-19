// Copyright 2026 gta-multiverse authors.
//
// Applies graphics choices edited in the game's ini while the guest runs.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_GRAPHICS_WATCH_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_GRAPHICS_WATCH_H_

namespace multiverse_guest {

// Looks at the ini about once a second and re-reads its graphics choices when
// it has changed, logging which effects are then on. Call with the game folder
// as the current directory.
void ApplyGraphicsEdits();

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_GRAPHICS_WATCH_H_
