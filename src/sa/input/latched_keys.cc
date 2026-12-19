// Clears stale "pressed since last call" key bits when a trigger goes down.

#include "sa/input/latched_keys.h"

#include <windows.h>

#include <vector>

#include "core/files/log.h"
#include "sa/hooks/frame_events.h"

namespace multiverse::sa {
namespace {

// GetKeyState's high bit: the key is down.
constexpr SHORT kKeyDown = static_cast<SHORT>(0x8000);

int trigger_key = 0;
std::vector<int> cleared_keys;
bool is_trigger_held = false;

void ClearOnTriggerEdge() {
  const bool is_down = (GetKeyState(trigger_key) & kKeyDown) != 0;
  const bool is_new_press = is_down && !is_trigger_held;
  if (is_new_press) {
    // The result is the stale press being consumed; drop it.
    for (const int key : cleared_keys) {
      GetAsyncKeyState(key);
    }
    core::Log("latched keys: cleared %zu keys on key 0x%02X",
              cleared_keys.size(), trigger_key);
  }
  is_trigger_held = is_down;
}

}  // namespace

bool ClearLatchedKeysOnPress(int trigger, std::initializer_list<int> keys) {
  trigger_key = trigger;
  cleared_keys.assign(keys);
  return RunEveryFrame(&ClearOnTriggerEdge);
}

}  // namespace multiverse::sa
