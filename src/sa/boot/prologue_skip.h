// Skips the opening of a new game: the prologue cutscenes (mission INTRO)
// and the first story mission ("In the Beginning", INTRO1). Each mission is
// still started by the story scripts, but its body is skipped, so the
// world and story state end up as if the player had played them.

#ifndef GTA_MULTIVERSE_SRC_SA_BOOT_PROLOGUE_SKIP_H_
#define GTA_MULTIVERSE_SRC_SA_BOOT_PROLOGUE_SKIP_H_

namespace multiverse::sa {

// Must run before the first mission starts. Returns false if the hook was
// skipped.
bool InstallPrologueSkip();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_BOOT_PROLOGUE_SKIP_H_
