// Redirects the game's user files folder.

#include "sa/boot/user_files.h"

#include <windows.h>

#include <cstring>
#include <string>

#include "core/files/log.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"
#include "sa/hooks/startup.h"

namespace multiverse::sa {
namespace {

// The game's buffer is MAX_PATH-sized; stay well inside it.
constexpr std::size_t kUserFilesFolderCapacity = MAX_PATH;

std::string& RedirectedFolder() {
  static std::string folder;
  return folder;
}

char* __cdecl GetUserFilesFolder() {
  char* buffer = core::FromAddress<char*>(address::kUserFilesFolder);
  std::strncpy(buffer, RedirectedFolder().c_str(),
               kUserFilesFolderCapacity - 1);
  buffer[kUserFilesFolderCapacity - 1] = '\0';
  CreateDirectoryA(buffer, nullptr);
  return buffer;
}

// Points every caller back at GetUserFilesFolder above, overriding plugins
// that loaded after this one and retargeted them, and refreshes the path the
// game computed before plugins loaded (dinput8 loader).
void ReclaimCallers() {
  GetUserFilesFolder();
  for (const core::Address call : address::kGetUserFilesFolderCalls) {
    core::Address previous = 0;
    core::RedirectCall("user files caller", call, &GetUserFilesFolder,
                       &previous);
  }
}

}  // namespace

bool InstallUserFilesRedirect(const std::filesystem::path& folder) {
  RedirectedFolder() = folder.string();
  const bool is_too_long =
      RedirectedFolder().size() >= kUserFilesFolderCapacity;
  if (is_too_long) {
    core::Log("user files folder path too long: %s",
              RedirectedFolder().c_str());
    return false;
  }
  core::Log("user files folder: %s", RedirectedFolder().c_str());
  const bool has_function_hook = core::ReplaceFunction(
      "user files folder", address::kGetUserFilesFolder,
      {0x83, 0xEC, 0x0C, 0x8D, 0x44, 0x24, 0x00}, &GetUserFilesFolder);
  const bool has_caller_hooks = RunAfterPluginsLoaded(&ReclaimCallers);
  return has_function_hook && has_caller_hooks;
}

}  // namespace multiverse::sa
