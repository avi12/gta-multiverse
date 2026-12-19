// Frame bridge test entry: `bridge_test host <x64 bridge_test.exe>`.
#include <windows.h>

#include <cstdio>
#include <string>

#include "bridge_test/report.h"
#include "bridge_test/roles.h"

int wmain(int argument_count, wchar_t** arguments) {
  // A crash must end the process, not wait behind a dialog.
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  const bool has_arguments = argument_count == 3;
  if (has_arguments) {
    const std::wstring role = arguments[1];
    const bool is_host = role == L"host";
    if (is_host) {
      return bridge_test::RunHost(arguments[2]);
    }

    const bool is_peer = role == L"peer";
    if (is_peer) {
      return bridge_test::RunPeer(arguments[2]);
    }
  }

  bridge_test::Fail("usage: bridge_test host <x64 bridge_test.exe>");
  return 1;
}
