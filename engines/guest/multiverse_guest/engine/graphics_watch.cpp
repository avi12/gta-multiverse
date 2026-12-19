// Copyright 2026 gta-multiverse authors.
//
// Watches the game's ini so graphics changes apply without a restart.

#ifdef MULTIVERSE_GUEST

#define WITHDINPUT
#include "common.h"
#include "crossplatform.h"
#include "platform.h"

#include "custompipes.h"
#include "postfx.h"

#include "multiverse_guest/engine/engine_state.h"
#include "multiverse_guest/engine/graphics_watch.h"
#include "multiverse_guest/engine/patched_symbols.h"

namespace multiverse_guest {
namespace {

constexpr ULONGLONG kPollMilliseconds = 1000;

void LogGraphics() {
  Log("Graphics: colour filter %d, neo data %d, vehicle pipe %d, rim light %d, "
      "lightmaps %d, road gloss %d",
      CPostFX::EffectSwitch, CustomPipes::neoTxd != nullptr ? 1 : 0,
      static_cast<int>(CustomPipes::VehiclePipeSwitch),
      CustomPipes::RimlightEnable ? 1 : 0, CustomPipes::LightmapEnable ? 1 : 0,
      CustomPipes::GlossEnable ? 1 : 0);
}

}  // namespace

void ApplyGraphicsEdits() {
  EngineState& state = State();
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now < state.next_ini_poll;
  if (is_too_soon) {
    return;
  }
  state.next_ini_poll = now + kPollMilliseconds;
  WIN32_FILE_ATTRIBUTE_DATA data = {};
  const bool is_missing =
      GetFileAttributesExA(gMultiverseIniName, GetFileExInfoStandard, &data) ==
      FALSE;
  if (is_missing) {
    return;
  }
  const bool is_unchanged =
      CompareFileTime(&data.ftLastWriteTime, &state.ini_written) == 0;
  if (is_unchanged) {
    return;
  }
  state.ini_written = data.ftLastWriteTime;
  if (MultiverseGuestReloadGraphics()) {
    LogGraphics();
  }
}

}  // namespace multiverse_guest

#endif  // MULTIVERSE_GUEST
