// A window beyond the left edge of the virtual screen that presents a Direct3D
// swap chain, as a game does: unlike GDI painting, that is not clipped to the
// screen, so DWM keeps composing it.
#include "capture/target_window.h"

#include <d3d11_1.h>
#include <windows.h>

#include "bridge/stamp/frame_stamp.h"
// Needs windows.h first.
#include <timeapi.h>
#include <wrl/client.h>

#include <cstdint>

namespace capture_test {
namespace {

using Microsoft::WRL::ComPtr;

constexpr std::int64_t kMicrosecondsPerSecond = 1'000'000;
constexpr DWORD kPaintMs = 16;
constexpr int kOffScreenMargin = 200;
constexpr std::uint32_t kWhite = 0x00FFFFFF;
constexpr float kByteMax = 255.0F;

class Painter {
 public:
  bool Create(HWND window) {
    DXGI_SWAP_CHAIN_DESC description{};
    description.BufferDesc.Width = kWindowWidth;
    description.BufferDesc.Height = kWindowHeight;
    description.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    description.BufferCount = 2;
    description.OutputWindow = window;
    description.Windowed = TRUE;
    description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    ComPtr<ID3D11DeviceContext> context;
    const bool is_created = SUCCEEDED(D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
        D3D11_SDK_VERSION, &description, &chain_, &device_, nullptr, &context));
    return is_created && SUCCEEDED(context.As(&context_));
  }

  void Paint() {
    ComPtr<ID3D11Texture2D> buffer;
    ComPtr<ID3D11RenderTargetView> view;
    const bool is_ready =
        SUCCEEDED(chain_->GetBuffer(0, IID_PPV_ARGS(&buffer))) &&
        SUCCEEDED(
            device_->CreateRenderTargetView(buffer.Get(), nullptr, &view));
    if (!is_ready) {
      return;
    }

    Fill(view.Get(), kBackground, nullptr);
    const std::uint32_t stamp = MicrosecondStamp();
    constexpr int kBlockWidth = kWindowWidth / kStampBits;
    for (int i = 0; i < kStampBits; ++i) {
      const D3D11_RECT block{i * kBlockWidth, 0, (i + 1) * kBlockWidth,
                             kStampHeight};
      const bool is_set = ((stamp >> static_cast<unsigned>(i)) & 1U) != 0;
      Fill(view.Get(), is_set ? kWhite : 0U, &block);
    }

    // The frame stamp, as the game's plugin draws it.
    constexpr int kCellWidth = static_cast<int>(
        static_cast<float>(kWindowWidth) * bridge::kStampCellWidth);
    constexpr int kCellHeight = static_cast<int>(
        static_cast<float>(kWindowHeight) * bridge::kStampCellHeight);
    for (int i = 0; i < bridge::kStampCells; ++i) {
      const D3D11_RECT cell{i * kCellWidth, kWindowHeight - kCellHeight,
                            (i + 1) * kCellWidth, kWindowHeight};
      const bool is_lit = bridge::IsStampCellLit(kStampedFrame, i);
      Fill(view.Get(), is_lit ? kWhite : 0U, &cell);
    }

    chain_->Present(0, 0);
  }

 private:
  void Fill(ID3D11View* view, std::uint32_t rgb, const D3D11_RECT* area) {
    const float colour[] = {static_cast<float>((rgb >> 16U) & 0xFFU) / kByteMax,
                            static_cast<float>((rgb >> 8U) & 0xFFU) / kByteMax,
                            static_cast<float>(rgb & 0xFFU) / kByteMax, 1.0F};
    context_->ClearView(view, colour, area, area == nullptr ? 0 : 1);
  }

  ComPtr<ID3D11Device> device_;
  ComPtr<ID3D11DeviceContext1> context_;
  ComPtr<IDXGISwapChain> chain_;
};

}  // namespace

std::uint32_t MicrosecondStamp() {
  LARGE_INTEGER now{};
  LARGE_INTEGER frequency{};
  QueryPerformanceCounter(&now);
  QueryPerformanceFrequency(&frequency);
  return static_cast<std::uint32_t>(
      (now.QuadPart / frequency.QuadPart * kMicrosecondsPerSecond) +
      (now.QuadPart % frequency.QuadPart * kMicrosecondsPerSecond /
       frequency.QuadPart));
}

int RunTargetWindow() {
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  const int left =
      GetSystemMetrics(SM_XVIRTUALSCREEN) - kWindowWidth - kOffScreenMargin;
  HWND window = CreateWindowExW(
      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"capture_test", WS_POPUP,
      left, 0, kWindowWidth, kWindowHeight, nullptr, nullptr, nullptr, nullptr);
  Painter painter;
  const bool is_ready = window != nullptr && painter.Create(window);
  if (!is_ready) {
    return 1;
  }

  ShowWindow(window, SW_SHOWNOACTIVATE);
  timeBeginPeriod(1);
  while (true) {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
      DispatchMessageW(&message);
    }

    painter.Paint();
    Sleep(kPaintMs);
  }
}

}  // namespace capture_test
