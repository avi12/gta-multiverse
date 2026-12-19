// The D3D11 video processor pass and the staging readback.
#include "capture/scaler.h"

#include <d3d11.h>
#include <windows.h>
#include <winrt/base.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "bridge/protocol.h"

namespace capture {

Size FitWithin(Size source) {
  const double scale =
      std::min({1.0, static_cast<double>(bridge::kMaxWidth) / source.width,
                static_cast<double>(bridge::kMaxHeight) / source.height});
  return {
      .width = std::max(1U, static_cast<std::uint32_t>(source.width * scale)),
      .height =
          std::max(1U, static_cast<std::uint32_t>(source.height * scale))};
}

Scaler::Scaler(ID3D11Device* device) {
  device_.copy_from(device);
  device_->GetImmediateContext(context_.put());
  video_device_ = device_.as<ID3D11VideoDevice>();
  video_context_ = context_.as<ID3D11VideoContext>();
}

void Scaler::Prepare(Size input, Size output) {
  const bool is_ready = input == input_ && output == output_;
  if (is_ready) {
    return;
  }

  D3D11_VIDEO_PROCESSOR_CONTENT_DESC content{};
  content.InputFrameFormat = D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE;
  content.InputWidth = input.width;
  content.InputHeight = input.height;
  content.OutputWidth = output.width;
  content.OutputHeight = output.height;
  content.Usage = D3D11_VIDEO_USAGE_PLAYBACK_NORMAL;
  winrt::check_hresult(video_device_->CreateVideoProcessorEnumerator(
      &content, enumerator_.put()));
  winrt::check_hresult(video_device_->CreateVideoProcessor(enumerator_.get(), 0,
                                                           processor_.put()));
  video_context_->VideoProcessorSetStreamAutoProcessingMode(processor_.get(), 0,
                                                            FALSE);

  D3D11_TEXTURE2D_DESC description{};
  description.Width = output.width;
  description.Height = output.height;
  description.MipLevels = 1;
  description.ArraySize = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.BindFlags = D3D11_BIND_RENDER_TARGET;
  winrt::check_hresult(
      device_->CreateTexture2D(&description, nullptr, scaled_.put()));
  description.Usage = D3D11_USAGE_STAGING;
  description.BindFlags = 0;
  description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  winrt::check_hresult(
      device_->CreateTexture2D(&description, nullptr, staging_.put()));

  D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC view{};
  view.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
  winrt::check_hresult(video_device_->CreateVideoProcessorOutputView(
      scaled_.get(), enumerator_.get(), &view, output_view_.put()));
  input_ = input;
  output_ = output;
}

Size Scaler::Scale(ID3D11Texture2D* source, const RECT& client,
                   std::byte* pixels) {
  D3D11_TEXTURE2D_DESC description{};
  source->GetDesc(&description);
  const Size output =
      FitWithin({static_cast<std::uint32_t>(client.right - client.left),
                 static_cast<std::uint32_t>(client.bottom - client.top)});
  Prepare({description.Width, description.Height}, output);

  D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC view{};
  view.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D;
  winrt::com_ptr<ID3D11VideoProcessorInputView> input_view;
  winrt::check_hresult(video_device_->CreateVideoProcessorInputView(
      source, enumerator_.get(), &view, input_view.put()));
  video_context_->VideoProcessorSetStreamSourceRect(processor_.get(), 0, TRUE,
                                                    &client);
  D3D11_VIDEO_PROCESSOR_STREAM stream{};
  stream.Enable = TRUE;
  stream.pInputSurface = input_view.get();
  winrt::check_hresult(video_context_->VideoProcessorBlt(
      processor_.get(), output_view_.get(), 0, 1, &stream));
  context_->CopyResource(staging_.get(), scaled_.get());
  Read(pixels);
  return output;
}

void Scaler::Read(std::byte* pixels) {
  D3D11_MAPPED_SUBRESOURCE mapped{};
  winrt::check_hresult(
      context_->Map(staging_.get(), 0, D3D11_MAP_READ, 0, &mapped));
  const std::size_t pitch = std::size_t{output_.width} * bridge::kBytesPerPixel;
  const auto* row = static_cast<const std::byte*>(mapped.pData);
  for (std::uint32_t i_row = 0; i_row < output_.height; ++i_row) {
    std::memcpy(pixels + (i_row * pitch), row, pitch);
    row += mapped.RowPitch;
  }

  context_->Unmap(staging_.get(), 0);
}

}  // namespace capture
