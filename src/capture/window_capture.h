// One Windows Graphics Capture session over a window, on a D3D11 device.
#ifndef CAPTURE_WINDOW_CAPTURE_H_
#define CAPTURE_WINDOW_CAPTURE_H_

#include <d3d11.h>
#include <windows.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>

#include <optional>

#include "bridge/shared_region.h"
#include "capture/hdr/tone_map.h"

namespace capture {

// A captured picture, valid while this object lives.
struct Frame {
  winrt::Windows::Graphics::Capture::Direct3D11CaptureFrame frame{nullptr};
  winrt::com_ptr<ID3D11Texture2D> texture;
  // The window's client area within the texture.
  RECT client{};
};

// Throws winrt::hresult_error where Windows refuses.
class WindowCapture {
 public:
  WindowCapture(ID3D11Device* device, HWND window);
  WindowCapture(const WindowCapture&) = delete;
  WindowCapture& operator=(const WindowCapture&) = delete;
  WindowCapture(WindowCapture&&) = delete;
  WindowCapture& operator=(WindowCapture&&) = delete;
  ~WindowCapture();

  // Signalled when a frame arrives.
  [[nodiscard]] HANDLE Arrived() const {
    return arrived_.get();
  }

  // The newest waiting frame, as SDR; its `frame` is null when there is none.
  Frame Take();

  // SDR white of the HDR display being tone mapped from; nothing on SDR.
  [[nodiscard]] std::optional<float> HdrWhite() const {
    return white_;
  }

 private:
  HWND window_;
  bridge::UniqueHandle arrived_;
  winrt::Windows::Graphics::DirectX::Direct3D11::IDirect3DDevice device_{
      nullptr};
  winrt::Windows::Graphics::SizeInt32 size_{};
  std::optional<float> white_;
  std::optional<ToneMapper> tone_mapper_;
  winrt::Windows::Graphics::Capture::Direct3D11CaptureFramePool pool_{nullptr};
  winrt::Windows::Graphics::Capture::GraphicsCaptureSession session_{nullptr};
};

}  // namespace capture

#endif  // CAPTURE_WINDOW_CAPTURE_H_
