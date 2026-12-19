// One full-screen pass: a triangle and the curve.
#include "capture/hdr/tone_map.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <winrt/base.h>

#include <array>
#include <string_view>

namespace capture {
namespace {

// Linear below the knee; above it, the brightest channel approaches 1 and the
// others follow, which keeps the hue.
constexpr std::string_view kShader = R"(
Texture2D<float4> source : register(t0);
cbuffer Light : register(b0) { float white; float3 padding; };

float4 Vertex(uint i : SV_VertexID) : SV_Position {
  float2 corner = float2((i << 1) & 2, i & 2);
  return float4(corner * float2(2, -2) + float2(-1, 1), 0, 1);
}

float4 Pixel(float4 at : SV_Position) : SV_Target {
  static const float knee = 0.9;
  float3 colour = max(source.Load(int3(at.xy, 0)).rgb, 0) / white;
  float peak = max(colour.r, max(colour.g, colour.b));
  if (peak > knee) {
    float room = 1 - knee;
    colour *= (knee + room * (1 - exp((knee - peak) / room))) / peak;
  }
  float3 encoded = colour <= 0.0031308
                       ? colour * 12.92
                       : 1.055 * pow(colour, 1 / 2.4) - 0.055;
  return float4(encoded, 1);
}
)";

// A constant buffer is a whole number of 16 bytes.
struct Light {
  float white;
  std::array<float, 3> padding;
};

winrt::com_ptr<ID3DBlob> Compile(const char* entry, const char* profile) {
  winrt::com_ptr<ID3DBlob> code;
  winrt::check_hresult(D3DCompile(
      kShader.data(), kShader.size(), nullptr, nullptr, nullptr, entry, profile,
      D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, code.put(), nullptr));
  return code;
}

}  // namespace

ToneMapper::ToneMapper(ID3D11Device* device, float white) {
  device_.copy_from(device);
  device_->GetImmediateContext(context_.put());
  const winrt::com_ptr<ID3DBlob> vertex = Compile("Vertex", "vs_5_0");
  const winrt::com_ptr<ID3DBlob> pixel = Compile("Pixel", "ps_5_0");
  winrt::check_hresult(device_->CreateVertexShader(
      vertex->GetBufferPointer(), vertex->GetBufferSize(), nullptr,
      vertex_shader_.put()));
  winrt::check_hresult(device_->CreatePixelShader(
      pixel->GetBufferPointer(), pixel->GetBufferSize(), nullptr,
      pixel_shader_.put()));
  const Light light = {.white = white};
  D3D11_BUFFER_DESC description{};
  description.ByteWidth = sizeof(light);
  description.Usage = D3D11_USAGE_IMMUTABLE;
  description.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
  D3D11_SUBRESOURCE_DATA data{};
  data.pSysMem = &light;
  winrt::check_hresult(
      device_->CreateBuffer(&description, &data, constants_.put()));
}

void ToneMapper::Prepare(UINT width, UINT height) {
  const bool is_ready = width == width_ && height == height_;
  if (is_ready) {
    return;
  }

  D3D11_TEXTURE2D_DESC description{};
  description.Width = width;
  description.Height = height;
  description.MipLevels = 1;
  description.ArraySize = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  description.BindFlags = D3D11_BIND_RENDER_TARGET;
  target_ = nullptr;
  target_view_ = nullptr;
  winrt::check_hresult(
      device_->CreateTexture2D(&description, nullptr, target_.put()));
  winrt::check_hresult(device_->CreateRenderTargetView(target_.get(), nullptr,
                                                       target_view_.put()));
  width_ = width;
  height_ = height;
}

winrt::com_ptr<ID3D11Texture2D> ToneMapper::Map(ID3D11Texture2D* source) {
  D3D11_TEXTURE2D_DESC description{};
  source->GetDesc(&description);
  Prepare(description.Width, description.Height);
  winrt::com_ptr<ID3D11ShaderResourceView> source_view;
  winrt::check_hresult(
      device_->CreateShaderResourceView(source, nullptr, source_view.put()));

  const D3D11_VIEWPORT viewport = {.TopLeftX = 0.0F,
                                   .TopLeftY = 0.0F,
                                   .Width = static_cast<float>(width_),
                                   .Height = static_cast<float>(height_),
                                   .MinDepth = 0.0F,
                                   .MaxDepth = 1.0F};
  const std::array<ID3D11RenderTargetView*, 1> targets = {target_view_.get()};
  const std::array<ID3D11ShaderResourceView*, 1> sources = {source_view.get()};
  const std::array<ID3D11Buffer*, 1> constants = {constants_.get()};
  context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
  context_->VSSetShader(vertex_shader_.get(), nullptr, 0);
  context_->PSSetShader(pixel_shader_.get(), nullptr, 0);
  context_->PSSetShaderResources(0, 1, sources.data());
  context_->PSSetConstantBuffers(0, 1, constants.data());
  context_->RSSetViewports(1, &viewport);
  context_->OMSetRenderTargets(1, targets.data(), nullptr);
  context_->Draw(3, 0);
  // Unbound, so the video processor may read the target.
  context_->ClearState();
  return target_;
}

}  // namespace capture
