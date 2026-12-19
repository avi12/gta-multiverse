// Turns a crash address into module, offset, function and line.

#include "core/files/fault.h"

#include <dbghelp.h>

#include <array>
#include <cstddef>

#include "core/files/log.h"
#include "core/memory/memory.h"

namespace multiverse::core {
namespace {

constexpr std::size_t kNameSize = 256;

void LogSource(Address address) {
  HANDLE process = GetCurrentProcess();
  SymSetOptions(SYMOPT_LOAD_LINES);
  if (!SymInitialize(process, nullptr, TRUE)) {
    return;
  }
  alignas(SYMBOL_INFO) std::array<std::byte, sizeof(SYMBOL_INFO) + kNameSize>
      storage = {};
  auto* const symbol = FromAddress<SYMBOL_INFO*>(AddressOf(storage.data()));
  symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
  symbol->MaxNameLen = kNameSize;
  if (SymFromAddr(process, address, nullptr, symbol)) {
    IMAGEHLP_LINE64 line = {.SizeOfStruct = sizeof(IMAGEHLP_LINE64)};
    DWORD column = 0;
    const bool has_line =
        SymGetLineFromAddr64(process, address, &column, &line) != FALSE;
    Log("fault: in %s at %s:%lu", &symbol->Name[0],
        has_line ? line.FileName : "?", has_line ? line.LineNumber : 0);
  }
  SymCleanup(process);
}

}  // namespace

HMODULE ModuleAt(Address address) {
  HMODULE module = nullptr;
  GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                         GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                     FromAddress<LPCWSTR>(address), &module);
  return module;
}

void LogFault(const EXCEPTION_RECORD& fault) {
  const Address address = AddressOf(fault.ExceptionAddress);
  const HMODULE module = ModuleAt(address);
  std::array<wchar_t, MAX_PATH> path = {};
  if (module) {
    GetModuleFileNameW(module, path.data(), MAX_PATH);
  }
  Log("fault: code %08lX in %ls+0x%X", fault.ExceptionCode, path.data(),
      static_cast<unsigned>(address - AddressOf(module)));
  LogSource(address);
}

}  // namespace multiverse::core
