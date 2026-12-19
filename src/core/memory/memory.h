// Conversions between the raw addresses of the game and typed pointers. This is
// the one place that reinterprets bits, so no other code needs a
// reinterpret_cast.

#ifndef GTA_MULTIVERSE_SRC_CORE_MEMORY_MEMORY_H_
#define GTA_MULTIVERSE_SRC_CORE_MEMORY_MEMORY_H_

#include <windows.h>

#include <bit>
#include <cstdint>

namespace multiverse::core {

using Address = std::uintptr_t;

// The data or function pointer at `address`.
template <typename Pointer>
Pointer FromAddress(Address address) {
  return std::bit_cast<Pointer>(address);
}

// The address a data or function pointer holds.
template <typename Pointer>
Address AddressOf(Pointer pointer) {
  return std::bit_cast<Address>(pointer);
}

// An exported function, as GetProcAddress returns it.
template <typename Function>
Function FunctionFrom(FARPROC exported) {
  return FromAddress<Function>(AddressOf(exported));
}

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_MEMORY_MEMORY_H_
