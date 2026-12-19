// Whether a window's display is HDR, and how bright it draws SDR white.
#ifndef CAPTURE_HDR_DISPLAY_H_
#define CAPTURE_HDR_DISPLAY_H_

#include <windows.h>

#include <optional>

namespace capture {

// SDR white in scRGB units (1 is 80 nits) if the window is on an HDR display,
// nothing on an SDR one.
std::optional<float> HdrWhiteOf(HWND window);

}  // namespace capture

#endif  // CAPTURE_HDR_DISPLAY_H_
