#include "test_host/crash_report.h"

#include <dbghelp.h>

#include <cstdio>

namespace multiverse::test_host {
namespace {

constexpr int kMaxCrashFrames = 32;

void PrintAddress(HANDLE process, DWORD64 address) {
  // SYMBOL_INFO ends in the first character of its name; the rest follows.
  struct {
    SYMBOL_INFO info;
    char rest_of_name[MAX_SYM_NAME];
  } buffer = {};
  SYMBOL_INFO* symbol = &buffer.info;
  symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
  symbol->MaxNameLen = MAX_SYM_NAME;
  DWORD64 displacement = 0;
  IMAGEHLP_LINE64 line = {};
  line.SizeOfStruct = sizeof(line);
  DWORD line_displacement = 0;
  const bool has_name =
      SymFromAddr(process, address, &displacement, symbol) != FALSE;
  const bool has_line =
      SymGetLineFromAddr64(process, address, &line_displacement, &line) !=
      FALSE;
  std::printf("  %08llx %s+0x%llx %s:%lu\n", address,
              has_name ? symbol->Name : "?", displacement,
              has_line ? line.FileName : "", has_line ? line.LineNumber : 0);
}

}  // namespace

LONG WINAPI ReportCrash(EXCEPTION_POINTERS* info) {
  HANDLE process = GetCurrentProcess();
  SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
  SymInitialize(process, nullptr, TRUE);
  std::printf("crash code=%08lx\n", info->ExceptionRecord->ExceptionCode);
  CONTEXT context = *info->ContextRecord;
  STACKFRAME64 frame = {};
  frame.AddrPC.Offset = context.Eip;
  frame.AddrPC.Mode = AddrModeFlat;
  frame.AddrFrame.Offset = context.Ebp;
  frame.AddrFrame.Mode = AddrModeFlat;
  frame.AddrStack.Offset = context.Esp;
  frame.AddrStack.Mode = AddrModeFlat;
  for (int i = 0;
       i < kMaxCrashFrames &&
       StackWalk64(IMAGE_FILE_MACHINE_I386, process, GetCurrentThread(), &frame,
                   &context, nullptr, SymFunctionTableAccess64,
                   SymGetModuleBase64, nullptr);
       ++i) {
    PrintAddress(process, frame.AddrPC.Offset);
  }
  std::fflush(stdout);
  return EXCEPTION_EXECUTE_HANDLER;
}

}  // namespace multiverse::test_host
