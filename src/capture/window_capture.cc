// The WinRT side: the capture item, its frame pool and the client-area crop.
#include "capture/window_capture.h"

#include <d3d11.h>
#include <dwmapi.h>
#include <dxgi.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.h>

#include <optional>

#include "capture/hdr/display.h"

namespace capture {
namespace {

namespace wgc = winrt::Windows::Graphics::Capture;
namespace directx = winrt::Windows::Graphics::DirectX;

constexpr int kPoolFrames = 2;
// The format of the frames: FP16 keeps what an HDR display shows above white.
directx::DirectXPixelFormat FormatFor(std::optional<float> white) {
  return white ? directx::DirectXPixelFormat::R16G16B16A16Float
               : directx::DirectXPixelFormat::B8G8R8A8UIntNormalized;
}

wgc::GraphicsCaptureItem ItemOf(HWND window) {
  const auto interop =
      winrt::get_activation_factory<wgc::GraphicsCaptureItem,
                                    IGraphicsCaptureItemInterop>();
  wgc::GraphicsCaptureItem item{nullptr};
  winrt::check_hresult(interop->CreateForWindow(
      window, winrt::guid_of<wgc::GraphicsCaptureItem>(),
      winrt::put_abi(item)));
  return item;
}

directx::Direct3D11::IDirect3DDevice Wrap(ID3D11Device* device) {
  winrt::com_ptr<IDXGIDevice> dxgi_device;
  winrt::check_hresult(device->QueryInterface(IID_PPV_ARGS(dxgi_device.put())));
  winrt::com_ptr<IInspectable> wrapped;
  winrt::check_hresult(
      CreateDirect3D11DeviceFromDXGIDevice(dxgi_device.get(), wrapped.put()));
  return wrapped.as<directx::Direct3D11::IDirect3DDevice>();
}

// Where the client area lies in a picture of the window's visible frame.
RECT ClientWithin(HWND window, winrt::Windows::Graphics::SizeInt32 size) {
  const RECT whole{0, 0, size.Width, size.Height};
  RECT bounds{};
  RECT client{};
  POINT origin{};
  const bool is_known =
      SUCCEEDED(DwmGetWindowAttribute(window, DWMWA_EXTENDED_FRAME_BOUNDS,
                                      &bounds, sizeof(bounds))) &&
      GetClientRect(window, &client) != FALSE &&
      ClientToScreen(window, &origin) != FALSE;
  if (!is_known) {
    return whole;
  }

  OffsetRect(&client, origin.x - bounds.left, origin.y - bounds.top);
  RECT visible{};
  const bool is_inside = IntersectRect(&visible, &client, &whole) != FALSE;
  return is_inside ? visible : whole;
}

}  // namespace

WindowCapture::WindowCapture(ID3D11Device* device, HWND window)
    : window_(window),
      arrived_(CreateEventW(nullptr, FALSE, FALSE, nullptr)),
      device_(Wrap(device)) {
  const wgc::GraphicsCaptureItem item = ItemOf(window);
  size_ = item.Size();
  white_ = HdrWhiteOf(window);
  if (white_) {
    tone_mapper_.emplace(device, *white_);
  }
  pool_ = wgc::Direct3D11CaptureFramePool::CreateFreeThreaded(
      device_, FormatFor(white_), kPoolFrames, size_);
  // The handler outlives no frame pool: the destructor closes the pool first.
  pool_.FrameArrived([event = arrived_.get()](const auto&, const auto&) {
    SetEvent(event);
  });
  session_ = pool_.CreateCaptureSession(item);
  session_.IsCursorCaptureEnabled(false);
  session_.IsBorderRequired(false);
  session_.StartCapture();
}

WindowCapture::~WindowCapture() {
  try {
    session_.Close();
    pool_.Close();
  } catch (const winrt::hresult_error&) {
    // The window is gone; releasing the objects is all that is left.
    session_ = nullptr;
  }
}

Frame WindowCapture::Take() {
  Frame taken;
  // Older frames are dropped, so the reader never lags behind.
  while (const auto next = pool_.TryGetNextFrame()) {
    taken.frame = next;
  }

  if (!taken.frame) {
    return taken;
  }

  const auto content = taken.frame.ContentSize();
  const bool is_resized =
      content.Width != size_.Width || content.Height != size_.Height;
  if (is_resized) {
    size_ = content;
    taken.frame = nullptr;
    pool_.Recreate(device_, FormatFor(white_), kPoolFrames, size_);
    return taken;
  }

  const auto access = taken.frame.Surface()
                          .as< ::Windows::Graphics::DirectX::Direct3D11::
                                   IDirect3DDxgiInterfaceAccess>();
  winrt::check_hresult(access->GetInterface(IID_PPV_ARGS(taken.texture.put())));
  if (tone_mapper_) {
    taken.texture = tone_mapper_->Map(taken.texture.get());
  }
  taken.client = ClientWithin(window_, size_);
  return taken;
}

}  // namespace capture
