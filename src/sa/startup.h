// Runs code once every ASI plugin has loaded. The ASI loader loads plugins
// late (after the game window exists) and all at once, so DllMain runs
// before the plugins that sort after ours; this lets multiverse have the
// last word on patches other plugins also make.

#ifndef GTA_MULTIVERSE_SRC_SA_STARTUP_H_
#define GTA_MULTIVERSE_SRC_SA_STARTUP_H_

namespace multiverse::sa {

using StartupCallback = void (*)();

// Registers `callback` to run once all plugins are loaded, before the game
// picks its video mode, in registration order. Must be called from DllMain.
// Returns false if the hook failed.
bool RunAfterPluginsLoaded(StartupCallback callback);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_STARTUP_H_
