// The C ABI of multiverse_rtx_live.dll, which the running game swaps in when it
// is rebuilt. Changing it needs a restart for multiverse_rtx.asi.

#ifndef GTA_MULTIVERSE_SRC_SA_RTX_LIVE_API_H_
#define GTA_MULTIVERSE_SRC_SA_RTX_LIVE_API_H_

extern "C" {

// Game thread only. `plugins` is the ASI loader's plugin folder.
__declspec(dllexport) void __cdecl MultiverseRtxFrame(const wchar_t* plugins);
__declspec(dllexport) void __cdecl MultiverseRtxStop();

}  // extern "C"

#endif  // GTA_MULTIVERSE_SRC_SA_RTX_LIVE_API_H_
