// Read/write view of the engine's CRunningScript (one SCM thread). Mirrors
// the field layout of plugin-sdk's CRunningScript; only fields multiverse
// uses are named.

#ifndef GTA_MULTIVERSE_SRC_SA_RUNNING_SCRIPT_H_
#define GTA_MULTIVERSE_SRC_SA_RUNNING_SCRIPT_H_

#include <cstddef>
#include <cstdint>

namespace multiverse::sa {

struct RunningScript {
  static constexpr std::size_t kStackDepth = 8;

  RunningScript* next;
  RunningScript* previous;
  char name[8];
  std::uint8_t* base_ip;
  std::uint8_t* ip;
  std::uint8_t* stack[kStackDepth];
  std::uint16_t stack_pointer;
};

static_assert(offsetof(RunningScript, name) == 0x08);
static_assert(offsetof(RunningScript, base_ip) == 0x10);
static_assert(offsetof(RunningScript, ip) == 0x14);
static_assert(offsetof(RunningScript, stack) == 0x18);
static_assert(offsetof(RunningScript, stack_pointer) == 0x38);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_RUNNING_SCRIPT_H_
