// Turns an HDR capture (FP16 scRGB) into an SDR picture on the GPU: SDR content
// comes back as it was, highlights roll off instead of clipping.
#ifndef CAPTURE_HDR_TONE_MAP_H_
#define CAPTURE_HDR_TONE_MAP_H_

#include <d3d11.h>
#include <winrt/base.h>

namespace capture {

// Throws winrt::hresult_error where Direct3D refuses.
class ToneMapper {
 public:
  // `white` is the scRGB value of SDR white.
  ToneMapper(ID3D11Device* device, float white);

  // The B8G8R8A8 picture of `source`, valid until the next call.
  winrt::com_ptr<ID3D11Texture2D> Map(ID3D11Texture2D* source);

 private:
  void Prepare(UINT width, UINT height);

  winrt::com_ptr<ID3D11Device> device_;
  winrt::com_ptr<ID3D11DeviceContext> context_;
  winrt::com_ptr<ID3D11VertexShader> vertex_shader_;
  winrt::com_ptr<ID3D11PixelShader> pixel_shader_;
  winrt::com_ptr<ID3D11Buffer> constants_;
  winrt::com_ptr<ID3D11Texture2D> target_;
  winrt::com_ptr<ID3D11RenderTargetView> target_view_;
  UINT width_ = 0;
  UINT height_ = 0;
};

}  // namespace capture

#endif  // CAPTURE_HDR_TONE_MAP_H_
