// Logs a test run's first exceptions with where they came from.

#include "sa/testing/exception_log.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <exception>
#include <iterator>

#include "core/files/fault.h"
#include "core/files/log.h"
#include "core/memory/memory.h"

namespace multiverse::sa {
namespace {

constexpr int kMaxLoggedExceptions = 2;
constexpr int kStackSlotsScanned = 256;
constexpr int kFramesWalked = 24;
constexpr core::Address kGameCodeBegin = 0x401000;
constexpr core::Address kGameCodeEnd = 0x857000;
int cpp_exceptions_logged = 0;
int access_violations_logged = 0;

constexpr DWORD kMsvcCppException = 0xE06D7363;
constexpr int kCppThrowObjectIndex = 1;
constexpr int kCppThrowInfoIndex = 2;

void LogGameReturnAddresses(const CONTEXT& context) {
  const auto* stack = core::FromAddress<const core::Address*>(context.Esp);
  for (int i_slot = 0; i_slot < kStackSlotsScanned; ++i_slot) {
    const core::Address value = stack[i_slot];
    const bool is_game_code = value >= kGameCodeBegin && value < kGameCodeEnd;
    if (is_game_code) {
      core::Log("  stack+%03X: %08X", i_slot * sizeof(core::Address), value);
    }
  }
}

// Writes "<module>+<offset>" for a code address.
void DescribeCodeAddress(core::Address address, wchar_t* text, size_t size) {
  const HMODULE module = core::ModuleAt(address);
  wchar_t path[MAX_PATH] = L"?";
  if (module) {
    GetModuleFileNameW(module, path, MAX_PATH);
  }
  const wchar_t* name = wcsrchr(path, L'\\');
  swprintf_s(text, size, L"%ls+%X", name != nullptr ? name + 1 : path,
             address - core::AddressOf(module));
}

// Logs the call chain by following saved frame pointers (game code and
// most plugins keep them), so the code that threw can be found.
void LogFrameChain(const CONTEXT& context) {
  core::Address frame = context.Ebp;
  for (int i_depth = 0; i_depth < kFramesWalked && frame != 0; ++i_depth) {
    core::Address next = 0;
    core::Address return_address = 0;
    __try {
      next = core::FromAddress<const core::Address*>(frame)[0];
      return_address = core::FromAddress<const core::Address*>(frame)[1];
    } __except (EXCEPTION_EXECUTE_HANDLER) {
      return;
    }
    wchar_t where[MAX_PATH + 16];
    DescribeCodeAddress(return_address, where, std::size(where));
    core::Log("  frame %2d: %08X %ls", i_depth, return_address, where);
    const bool is_chain_end = next <= frame;
    if (is_chain_end) {
      return;
    }
    frame = next;
  }
}

// The message of a thrown object, which may not be a readable std::exception.
const char* MessageOf(const std::exception& exception) {
  __try {
    return exception.what();
  } __except (EXCEPTION_EXECUTE_HANDLER) {
    return "?";
  }
}

// Names the module (plugin) that threw a C++ exception and, for
// std::exception, its message: an unhandled one ends in "Runtime Error!".
void LogCppException(const EXCEPTION_RECORD& record) {
  const HMODULE module =
      core::ModuleAt(record.ExceptionInformation[kCppThrowInfoIndex]);
  wchar_t name[MAX_PATH] = L"?";
  if (module) {
    GetModuleFileNameW(module, name, MAX_PATH);
  }
  const auto* object = core::FromAddress<const std::exception*>(
      record.ExceptionInformation[kCppThrowObjectIndex]);
  core::Log(
      "test harness: C++ exception thrown by %ls (first chance, may be "
      "caught): %s",
      name, MessageOf(*object));
}

// Logs access violations with the game return addresses on the stack, and
// C++ exceptions with their origin, so a crash in an unattended run can be
// traced afterwards.
LONG CALLBACK LogAccessViolation(EXCEPTION_POINTERS* info) {
  const DWORD code = info->ExceptionRecord->ExceptionCode;
  const bool is_cpp_exception = code == kMsvcCppException;
  if (is_cpp_exception) {
    const bool is_over_log_limit =
        cpp_exceptions_logged++ >= kMaxLoggedExceptions;
    if (is_over_log_limit) {
      return EXCEPTION_CONTINUE_SEARCH;
    }
    LogCppException(*info->ExceptionRecord);
    LogFrameChain(*info->ContextRecord);
    return EXCEPTION_CONTINUE_SEARCH;
  }
  const bool is_ignored = code != EXCEPTION_ACCESS_VIOLATION ||
                          access_violations_logged++ >= kMaxLoggedExceptions;
  if (is_ignored) {
    return EXCEPTION_CONTINUE_SEARCH;
  }
  const CONTEXT& context = *info->ContextRecord;
  core::Log(
      "test harness: access violation at %08X reading %08X "
      "(eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X)",
      context.Eip,
      static_cast<unsigned>(info->ExceptionRecord->ExceptionInformation[1]),
      context.Eax, context.Ecx, context.Edx, context.Esi, context.Edi);
  LogGameReturnAddresses(context);
  return EXCEPTION_CONTINUE_SEARCH;
}

}  // namespace

void LogExceptions() {
  AddVectoredExceptionHandler(1, &LogAccessViolation);
}

}  // namespace multiverse::sa
