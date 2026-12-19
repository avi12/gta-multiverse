// Copyright 2026 gta-multiverse authors.
//
// Holds the guest's state, writes its log and binds its render target.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include <cstdarg>
#include <cstdio>
#include <memory>

#include "multiverse_guest/engine/engine_state.h"
#include "multiverse_guest/engine/patched_symbols.h"

namespace multiverse_guest {

EngineState& State() {
  static EngineState state;
  return state;
}

void Log(const char* format, ...) {
  const EngineState& state = State();
  const bool is_log_off = state.log_path[0] == '\0';
  if (is_log_off) {
    return;
  }
  const std::unique_ptr<FILE, decltype(&std::fclose)> file(
      std::fopen(state.log_path, "a"), &std::fclose);
  if (!file) {
    return;
  }
  va_list args = nullptr;
  va_start(args, format);
  std::vfprintf(file.get(), format, args);
  va_end(args);
  std::fputc('\n', file.get());
}

void BindTarget() {
  const EngineState& state = State();
  rw::d3d::setExternalTarget(state.color, state.depth, state.width,
                             state.height);
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
