// The game's refusal to start beside another copy of itself.

#ifndef GTA_MULTIVERSE_SRC_SA_BOOT_SINGLE_INSTANCE_H_
#define GTA_MULTIVERSE_SRC_SA_BOOT_SINGLE_INSTANCE_H_

namespace multiverse::sa {

// A crashed game Windows cannot finish closing keeps the lock until a reboot,
// so only a copy that is still alive counts. With `should_allow_live`, even that
// one does not (test runs beside a game being played). Call before WinMain.
bool RelaxSingleInstance(bool should_allow_live);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_BOOT_SINGLE_INSTANCE_H_
