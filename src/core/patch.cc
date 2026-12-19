#include "core/patch.h"

#include <cstring>
#include <injector/injector.hpp>

#include "core/log.h"

namespace multiverse::core {
namespace {

constexpr std::uint8_t kCallOpcode = 0xE8;
constexpr std::size_t kBranchSize = 5;

void* AsPointer(Address address) {
  return reinterpret_cast<void*>(address);
}

}  // namespace

bool BytesMatch(Address address, std::initializer_list<std::uint8_t> expected) {
  injector::scoped_unprotect guard(address, expected.size());
  return std::memcmp(AsPointer(address), expected.begin(), expected.size()) ==
         0;
}

bool PatchBytes(const char* name, Address address,
                std::initializer_list<std::uint8_t> expected,
                std::initializer_list<std::uint8_t> replacement) {
  if (expected.size() != replacement.size() || !BytesMatch(address, expected)) {
    Log("patch %s at %08X skipped: unexpected bytes", name, address);
    return false;
  }
  injector::WriteMemoryRaw(address,
                           const_cast<std::uint8_t*>(replacement.begin()),
                           replacement.size(), true);
  Log("patch %s at %08X applied", name, address);
  return true;
}

bool PatchDword(const char* name, Address address, std::uint32_t expected,
                std::uint32_t replacement) {
  if (injector::ReadMemory<std::uint32_t>(address, true) != expected) {
    Log("patch %s at %08X skipped: unexpected value", name, address);
    return false;
  }
  injector::WriteMemory<std::uint32_t>(address, replacement, true);
  Log("patch %s at %08X applied", name, address);
  return true;
}

bool RedirectCall(const char* name, Address call_site, const void* hook,
                  Address* original) {
  if (injector::ReadMemory<std::uint8_t>(call_site, true) != kCallOpcode) {
    Log("hook %s at %08X skipped: not a call", name, call_site);
    return false;
  }
  *original = injector::GetBranchDestination(call_site, true).as_int();
  injector::MakeCALL(call_site, const_cast<void*>(hook), true);
  Log("hook %s at %08X installed (chains to %08X)", name, call_site, *original);
  return true;
}

bool ReplaceFunction(const char* name, Address function,
                     std::initializer_list<std::uint8_t> expected_prologue,
                     const void* hook) {
  if (expected_prologue.size() < kBranchSize ||
      !BytesMatch(function, expected_prologue)) {
    Log("hook %s at %08X skipped: unexpected prologue", name, function);
    return false;
  }
  injector::MakeJMP(function, const_cast<void*>(hook), true);
  Log("hook %s at %08X installed", name, function);
  return true;
}

bool ReplaceImport(const char* name, Address slot, const void* hook,
                   Address* original) {
  *original = injector::ReadMemory<Address>(slot, true);
  if (*original == 0) {
    Log("import %s at %08X skipped: empty slot", name, slot);
    return false;
  }
  injector::WriteMemory<Address>(slot, reinterpret_cast<Address>(hook), true);
  Log("import %s at %08X replaced", name, slot);
  return true;
}

}  // namespace multiverse::core
