// Copyright 2026 gta-multiverse authors.
//
// The test host's last words when it, or the guest inside it, crashes.

#ifndef GTA_MULTIVERSE_TOOLS_TEST_HOST_CRASH_REPORT_H_
#define GTA_MULTIVERSE_TOOLS_TEST_HOST_CRASH_REPORT_H_

#include <windows.h>

namespace multiverse::test_host {

// Prints the faulting address and stack, symbolized from the guest's PDB. For
// SetUnhandledExceptionFilter.
LONG WINAPI ReportCrash(EXCEPTION_POINTERS* info);

}  // namespace multiverse::test_host

#endif  // GTA_MULTIVERSE_TOOLS_TEST_HOST_CRASH_REPORT_H_
