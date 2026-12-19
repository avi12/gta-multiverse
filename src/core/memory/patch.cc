// Byte-verified writes, call redirects and import swaps in the game image.

#include "core/memory/patch.h"

#include <cstring>
#include <injector/injector.hpp>
#include <vector>

#include "core/files/log.h"

namespace multiverse::core {
namespace {

constexpr std::uint8_t kCallOpcode = 0xE8;
constexpr std::size_t kBranchSize = 5;

// True when the bytes at `address` equal `expected`.
bool BytesMatch(Address address, std::initializer_list<std::uint8_t> expected) {
  const injector::scoped_unprotect guard(address, expected.size());
  return std::memcmp(FromAddress<const void*>(address), expected.begin(),
                     expected.size()) == 0;
}

}  // namespace

bool PatchBytes(const char* name, Address address,
                std::initializer_list<std::uint8_t> expected,
                std::initializer_list<std::uint8_t> replacement) {
  const bool is_mismatch =
      expected.size() != replacement.size() || !BytesMatch(address, expected);
  if (is_mismatch) {
    Log("patch %s at %08X skipped: unexpected bytes", name, address);
    return false;
  }
  std::vector<std::uint8_t> bytes(replacement);
  injector::WriteMemoryRaw(address, bytes.data(), bytes.size(), true);
  Log("patch %s at %08X applied", name, address);
  return true;
}

bool PatchDword(const char* name, Address address, std::uint32_t expected,
                std::uint32_t replacement) {
  const bool is_unexpected =
      injector::ReadMemory<std::uint32_t>(address, true) != expected;
  if (is_unexpected) {
    Log("patch %s at %08X skipped: unexpected value", name, address);
    return false;
  }
  injector::WriteMemory<std::uint32_t>(address, replacement, true);
  Log("patch %s at %08X applied", name, address);
  return true;
}

bool RedirectCall(const char* name, Address call_site, const void* hook,
                  Address* original) {
  const bool is_not_call =
      injector::ReadMemory<std::uint8_t>(call_site, true) != kCallOpcode;
  if (is_not_call) {
    Log("hook %s at %08X skipped: not a call", name, call_site);
    return false;
  }
  *original = injector::GetBranchDestination(call_site, true).as_int();
  injector::MakeCALL(call_site, AddressOf(hook), true);
  Log("hook %s at %08X installed (chains to %08X)", name, call_site, *original);
  return true;
}

bool ReplaceFunction(const char* name, Address function,
                     std::initializer_list<std::uint8_t> expected_prologue,
                     const void* hook) {
  const bool is_mismatch = expected_prologue.size() < kBranchSize ||
                           !BytesMatch(function, expected_prologue);
  if (is_mismatch) {
    Log("hook %s at %08X skipped: unexpected prologue", name, function);
    return false;
  }
  injector::MakeJMP(function, AddressOf(hook), true);
  Log("hook %s at %08X installed", name, function);
  return true;
}

bool ReplaceImport(const char* name, Address slot, const void* hook,
                   Address* original) {
  *original = injector::ReadMemory<Address>(slot, true);
  const bool is_empty_slot = *original == 0;
  if (is_empty_slot) {
    Log("import %s at %08X skipped: empty slot", name, slot);
    return false;
  }
  injector::WriteMemory<Address>(slot, AddressOf(hook), true);
  Log("import %s at %08X replaced", name, slot);
  return true;
}

}  // namespace multiverse::core
