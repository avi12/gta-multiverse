// Caps the frame rate. Without the menu's Frame Limiter the game renders
// as fast as it can (over a thousand frames a second on a fast machine),
// and with it at 30.

#ifndef GTA_MULTIVERSE_SRC_SA_WINDOW_FRAME_LIMITER_H_
#define GTA_MULTIVERSE_SRC_SA_WINDOW_FRAME_LIMITER_H_

namespace multiverse::sa {

// Frame cap meaning "the primary monitor's refresh rate".
inline constexpr int kMonitorRefreshRate = -1;

// Must run before WinMain. Always limits frames, to `fps` or the primary
// monitor's refresh rate. Returns false if a hook was skipped.
bool InstallFrameLimiter(int fps);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_WINDOW_FRAME_LIMITER_H_
