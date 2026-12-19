// Read/write view of the engine's CRunningScript (one SCM thread). Mirrors
// the field layout of plugin-sdk's CRunningScript; only fields multiverse
// uses are named.

#ifndef GTA_MULTIVERSE_SRC_SA_SCRIPT_RUNNING_SCRIPT_H_
#define GTA_MULTIVERSE_SRC_SA_SCRIPT_RUNNING_SCRIPT_H_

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

inline constexpr std::size_t kNameOffset = 0x08;
inline constexpr std::size_t kBaseIpOffset = 0x10;
inline constexpr std::size_t kIpOffset = 0x14;
inline constexpr std::size_t kStackOffset = 0x18;
inline constexpr std::size_t kStackPointerOffset = 0x38;
static_assert(offsetof(RunningScript, name) == kNameOffset);
static_assert(offsetof(RunningScript, base_ip) == kBaseIpOffset);
static_assert(offsetof(RunningScript, ip) == kIpOffset);
static_assert(offsetof(RunningScript, stack) == kStackOffset);
static_assert(offsetof(RunningScript, stack_pointer) == kStackPointerOffset);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_SCRIPT_RUNNING_SCRIPT_H_
