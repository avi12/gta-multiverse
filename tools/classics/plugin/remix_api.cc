// The one call this plugin makes into Remix's bridge API: setting an option of
// the running renderer. The ABI is that of the Remix 1.6.1 x86 bridge client.
#include "remix_api.h"

#include <windows.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <format>

#include "core/memory/memory.h"
#include "log.h"

namespace classics {
namespace {

using ErrorCode = int;
using SetConfigVariable = ErrorCode(__stdcall*)(const char*, const char*);

constexpr ErrorCode kSuccess = 0;
constexpr int kInitializeInfoType = 1;
// Remix API 0.6.0, packed as major << 48 | minor << 16 | patch.
constexpr std::uint64_t kApiVersion = 6ULL << 16U;
// The interface is 22 function pointers; SetConfigVariable is the eleventh.
constexpr std::size_t kInterfaceSlots = 22;
constexpr std::size_t kSetConfigVariableSlot = 10;

struct InitializeInfo {
  int type = kInitializeInfoType;
  void* next = nullptr;
  std::uint64_t version = kApiVersion;
};

using Interface = std::array<void*, kInterfaceSlots>;
using InitializeLibrary = ErrorCode(__stdcall*)(const InitializeInfo*,
                                                Interface*);

// Null until the bridge server is up and the API is enabled in bridge.conf.
SetConfigVariable Connect() {
  static SetConfigVariable setter = nullptr;
  const bool is_connected = setter != nullptr;
  if (is_connected) {
    return setter;
  }

  const std::filesystem::path path = GameFolder() / "d3d9.dll";
  const HMODULE bridge = GetModuleHandleW(path.c_str());
  const bool is_missing = bridge == nullptr;
  if (is_missing) {
    Log("remix api: d3d9.dll is not loaded");
    return nullptr;
  }

  const auto initialize = multiverse::core::FunctionFrom<InitializeLibrary>(
      GetProcAddress(bridge, "remixapi_InitializeLibrary"));
  const bool is_other_d3d9 = initialize == nullptr;
  if (is_other_d3d9) {
    Log("remix api: d3d9.dll is not the Remix bridge");
    return nullptr;
  }

  const InitializeInfo info;
  Interface functions{};
  const ErrorCode error = initialize(&info, &functions);
  const bool has_failed = error != kSuccess;
  if (has_failed) {
    Log(std::format("remix api: initialize failed with {}", error));
    return nullptr;
  }

  setter = multiverse::core::FromAddress<SetConfigVariable>(
      multiverse::core::AddressOf(functions[kSetConfigVariableSlot]));
  return setter;
}

}  // namespace

bool SetRemixOption(const std::string& key, const std::string& value) {
  auto* const setter = Connect();
  const bool is_unreachable = setter == nullptr;
  if (is_unreachable) {
    return false;
  }

  const ErrorCode error = setter(key.c_str(), value.c_str());
  const bool is_applied = error == kSuccess;
  Log(std::format("live: {} = {} {}", key, value,
                  is_applied ? "applied" : "refused"));
  return is_applied;
}

}  // namespace classics
