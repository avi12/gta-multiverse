// Scales a captured client area on the GPU to fit the bridge's picture, and
// reads the result back into its slot.
#ifndef CAPTURE_SCALER_H_
#define CAPTURE_SCALER_H_

#include <d3d11.h>
#include <windows.h>
#include <winrt/base.h>

#include <cstddef>
#include <cstdint>

namespace capture {

struct Size {
  std::uint32_t width = 0;
  std::uint32_t height = 0;
  bool operator==(const Size&) const = default;
};

// The largest size of the same shape within the bridge's, never larger than
// the source.
Size FitWithin(Size source);

// Throws winrt::hresult_error where Direct3D refuses.
class Scaler {
 public:
  explicit Scaler(ID3D11Device* device);

  // Writes `client` of `source` to `pixels`, rows `width * 4` apart, and
  // returns the written size.
  Size Scale(ID3D11Texture2D* source, const RECT& client, std::byte* pixels);

  // Writes the last scaled picture again; only after a Scale.
  void Read(std::byte* pixels);

 private:
  void Prepare(Size input, Size output);

  winrt::com_ptr<ID3D11Device> device_;
  winrt::com_ptr<ID3D11DeviceContext> context_;
  winrt::com_ptr<ID3D11VideoDevice> video_device_;
  winrt::com_ptr<ID3D11VideoContext> video_context_;
  winrt::com_ptr<ID3D11VideoProcessorEnumerator> enumerator_;
  winrt::com_ptr<ID3D11VideoProcessor> processor_;
  winrt::com_ptr<ID3D11Texture2D> scaled_;
  winrt::com_ptr<ID3D11Texture2D> staging_;
  winrt::com_ptr<ID3D11VideoProcessorOutputView> output_view_;
  Size input_;
  Size output_;
};

}  // namespace capture

#endif  // CAPTURE_SCALER_H_
