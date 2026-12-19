// Redirects Idle's call to RenderEffects.

#include "plugins/portals/gameplay/hooks/after_effects.h"

#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "plugins/portals/gameplay/frames.h"
#include "sa/addresses.h"

namespace multiverse::portals {
namespace {

using RenderEffectsFn = void(__cdecl*)();

struct Hook {
  core::Address original = 0;
  Session* session = nullptr;
};

Hook& Installed() {
  static Hook hook;
  return hook;
}

void __cdecl RenderEffects() {
  core::FromAddress<RenderEffectsFn>(Installed().original)();
  DrawInHostWorld(*Installed().session);
}

}  // namespace

void DrawAfterEffects(Session& session) {
  Installed().session = &session;
  core::RedirectCall("effects", sa::address::kRenderEffectsCall, &RenderEffects,
                     &Installed().original);
}

void StopDrawingAfterEffects() {
  const bool is_installed = Installed().original != 0;
  if (!is_installed) {
    return;
  }
  core::Address ours = 0;
  core::RedirectCall("effects", sa::address::kRenderEffectsCall,
                     core::FromAddress<const void*>(Installed().original),
                     &ours);
  Installed().original = 0;
}

}  // namespace multiverse::portals
