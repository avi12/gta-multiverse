// Says where a crash happened, in words that can be traced to a source line.

#ifndef GTA_MULTIVERSE_SRC_CORE_FILES_FAULT_H_
#define GTA_MULTIVERSE_SRC_CORE_FILES_FAULT_H_

#include <windows.h>

#include <cstdint>

namespace multiverse::core {

// The module holding `address`, or null. Takes no reference on it.
HMODULE ModuleAt(std::uintptr_t address);

// Logs the exception's code, the module it happened in with the offset there,
// and the function and line when the module's symbols can be found.
void LogFault(const EXCEPTION_RECORD& fault);

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_FILES_FAULT_H_
