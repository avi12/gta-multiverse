// Verified code patching: every write first checks that the game bytes are
// the ones we expect, so a different exe version or a conflicting mod makes
// a patch skip (and log) instead of corrupting code.

#ifndef GTA_MULTIVERSE_SRC_CORE_MEMORY_PATCH_H_
#define GTA_MULTIVERSE_SRC_CORE_MEMORY_PATCH_H_

#include <cstdint>
#include <initializer_list>

#include "core/memory/memory.h"

namespace multiverse::core {

// The opcodes patches are commonly written with.
inline constexpr std::uint8_t kNop = 0x90;
inline constexpr std::uint8_t kJmpShort = 0xEB;

// Overwrites the bytes at `address` with `replacement` when they currently
// equal `expected` (same length). Returns whether the patch was applied.
bool PatchBytes(const char* name, Address address,
                std::initializer_list<std::uint8_t> expected,
                std::initializer_list<std::uint8_t> replacement);

// Overwrites a 32-bit value (e.g. a jump-table entry) when it equals
// `expected`.
bool PatchDword(const char* name, Address address, std::uint32_t expected,
                std::uint32_t replacement);

// Points the `call rel32` at `call_site` to `hook`. Stores the previous
// destination (the game function, or another mod's hook) in `*original` so
// the hook can chain to it. Fails if `call_site` is not a call.
bool RedirectCall(const char* name, Address call_site, const void* hook,
                  Address* original);

// Replaces the function at `function` with a `jmp` to `hook` when its first
// bytes equal `expected_prologue` (at least 5 bytes).
bool ReplaceFunction(const char* name, Address function,
                     std::initializer_list<std::uint8_t> expected_prologue,
                     const void* hook);

// Points the import address table slot `slot` at `hook`, storing the
// previous function in `*original`.
bool ReplaceImport(const char* name, Address slot, const void* hook,
                   Address* original);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_MEMORY_PATCH_H_
