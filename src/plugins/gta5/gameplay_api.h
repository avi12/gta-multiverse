// What the GTA V loader (multiverse_gta5.asi) calls in the logic it swaps
// (multiverse_gta5_gameplay.dll). Every call is made on the script thread.
// Changing this needs a game restart.

#ifndef GTA_MULTIVERSE_SRC_PLUGINS_GTA5_GAMEPLAY_API_H_
#define GTA_MULTIVERSE_SRC_PLUGINS_GTA5_GAMEPLAY_API_H_

extern "C" {

// Starts a session that appends to the log at `log`.
__declspec(dllexport) void* MultiverseGta5Start(const wchar_t* log);
// One frame; `is_enabled` is what F8 turns off and on. Never waits.
__declspec(dllexport) void MultiverseGta5Frame(void* session, bool is_enabled);
// Releases the camera and frees the session.
__declspec(dllexport) void MultiverseGta5Stop(void* session);

}  // extern "C"

#endif  // GTA_MULTIVERSE_SRC_PLUGINS_GTA5_GAMEPLAY_API_H_
