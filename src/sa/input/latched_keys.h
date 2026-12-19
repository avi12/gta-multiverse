// Windows remembers, per key, whether it was pressed since the last
// GetAsyncKeyState call for it (the low bit). The game never calls it, so
// a press from long ago still reads as "just pressed" to a plugin that
// polls that bit when its own screen opens.

#ifndef GTA_MULTIVERSE_SRC_SA_INPUT_LATCHED_KEYS_H_
#define GTA_MULTIVERSE_SRC_SA_INPUT_LATCHED_KEYS_H_

#include <initializer_list>

namespace multiverse::sa {

// Must run before WinMain. Whenever `trigger` (a virtual-key code) goes
// down, forgets earlier presses of `keys`. The trigger is read from the
// game's message queue (GetKeyState), so its own latched bit is left for
// the plugin that waits for it. Returns false if the hook failed.
bool ClearLatchedKeysOnPress(int trigger, std::initializer_list<int> keys);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_INPUT_LATCHED_KEYS_H_
