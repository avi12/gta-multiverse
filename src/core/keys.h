// What Windows' key state calls answer.

#ifndef GTA_MULTIVERSE_SRC_CORE_KEYS_H_
#define GTA_MULTIVERSE_SRC_CORE_KEYS_H_

#include <windows.h>

namespace multiverse::core {

// Whether a GetKeyState or GetAsyncKeyState answer says the key is held: its
// high bit.
inline bool IsKeyHeld(SHORT state) {
  constexpr SHORT kHeld = static_cast<SHORT>(0x8000);
  return (state & kHeld) != 0;
}

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_KEYS_H_
