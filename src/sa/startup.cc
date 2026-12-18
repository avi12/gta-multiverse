#include "sa/startup.h"

#include <vector>

#include "core/log.h"
#include "core/patch.h"
#include "sa/addresses.h"

namespace multiverse::sa {
namespace {

using GetNumSubSystemsFn = int(__cdecl*)();
core::Address original_call = 0;

std::vector<StartupCallback>& Callbacks() {
  static std::vector<StartupCallback> callbacks;
  return callbacks;
}

int __cdecl AfterPluginsLoaded() {
  core::Log("plugins loaded: running %zu start-up callbacks",
            Callbacks().size());
  for (StartupCallback callback : Callbacks()) callback();
  Callbacks().clear();
  return reinterpret_cast<GetNumSubSystemsFn>(original_call)();
}

}  // namespace

bool RunAfterPluginsLoaded(StartupCallback callback) {
  if (original_call == 0 &&
      !core::RedirectCall("after plugins loaded",
                          address::kAfterPluginsLoadedCall, &AfterPluginsLoaded,
                          &original_call)) {
    return false;
  }
  Callbacks().push_back(callback);
  return true;
}

}  // namespace multiverse::sa
