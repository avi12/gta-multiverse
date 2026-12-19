// Start-up points for code that must run after every ASI plugin has loaded
// (so multiverse has the last word on patches other plugins also make) or
// once the game window exists.

#ifndef GTA_MULTIVERSE_SRC_SA_HOOKS_STARTUP_H_
#define GTA_MULTIVERSE_SRC_SA_HOOKS_STARTUP_H_

namespace multiverse::sa {

using StartupCallback = void (*)();

// Registers `callback` to run once, as soon as all plugins are loaded: at
// WinMain when the loader loads plugins early (vorbisFile.dll proxy), else
// when the game starts choosing its video mode. Must be called from
// DllMain. Returns false if the hooks failed.
bool RunAfterPluginsLoaded(StartupCallback callback);

// Registers `callback` to run once the game window exists, before the game
// chooses its video mode (after every RunAfterPluginsLoaded callback). Must
// be called from DllMain. Returns false if the hook failed.
bool RunOnceWindowExists(StartupCallback callback);

// Lets the game start beside a leftover copy of it that has no window, and
// makes it end at once when it quits: with guest engines loaded, a normal exit
// can leave a process that never dies and blocks the next launch. Must be
// called from DllMain.
bool InstallCleanExit();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_HOOKS_STARTUP_H_
