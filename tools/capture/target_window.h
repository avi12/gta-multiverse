// The test's window to capture: off every screen, never activated, repainted
// with the time it was painted. And the stamp's layout, which the test reads.
#ifndef CAPTURE_TARGET_WINDOW_H_
#define CAPTURE_TARGET_WINDOW_H_

#include <cstdint>

namespace capture_test {

// Larger than the bridge's picture, so that the helper has to scale.
inline constexpr int kWindowWidth = 2560;
inline constexpr int kWindowHeight = 1440;
// The stamp: one black or white block per bit across the top of the window.
inline constexpr int kStampBits = 32;
inline constexpr int kStampHeight = 180;
// The rest of the window, as 0x00RRGGBB.
inline constexpr std::uint32_t kBackground = 0x002060C0;

// The host frame the window's frame stamp names.
inline constexpr std::uint16_t kStampedFrame = 0x2B5D;

// QueryPerformanceCounter in microseconds, truncated to the stamp.
std::uint32_t MicrosecondStamp();

// Paints at about 60 Hz until the process is ended. Returns non-zero if there
// is no window.
int RunTargetWindow();

}  // namespace capture_test

#endif  // CAPTURE_TARGET_WINDOW_H_
