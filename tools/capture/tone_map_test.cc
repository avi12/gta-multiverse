// Mid grey must come back exactly, white nearly, and a highlight must stay
// below clipping order: brighter than white, its hue kept.
#include "capture/tone_map_test.h"

#include <DirectXPackedVector.h>
#include <d3d11.h>
#include <winrt/base.h>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "capture/hdr/tone_map.h"

namespace capture_test {
namespace {

constexpr float kWhite = 2.5F;
constexpr UINT kTexels = 3;
constexpr UINT kChannels = 4;
constexpr int kTolerance = 2;

using Texel = std::array<std::uint8_t, kChannels>;

struct Colour {
  float red;
  float green;
  float blue;
};

// Scene light relative to white, and the B, G, R it must become.
struct Case {
  Colour light;
  Texel expected;
};

constexpr std::array<Case, kTexels> kCases = {{
    {.light = {0.5F, 0.5F, 0.5F}, .expected = {188, 188, 188, 255}},
    {.light = {1.0F, 1.0F, 1.0F}, .expected = {251, 251, 251, 255}},
    {.light = {8.0F, 4.0F, 0.0F}, .expected = {0, 188, 255, 255}},
}};

bool IsNear(const Texel& seen, const Texel& expected) {
  bool is_near = true;
  for (UINT i_channel = 0; i_channel < kChannels; ++i_channel) {
    is_near = is_near && std::abs(int{seen[i_channel]} -
                                  int{expected[i_channel]}) <= kTolerance;
  }

  return is_near;
}

winrt::com_ptr<ID3D11Texture2D> Source(ID3D11Device* device) {
  std::array<DirectX::PackedVector::HALF, std::size_t{kTexels} * kChannels>
      halves{};
  for (UINT i_texel = 0; i_texel < kTexels; ++i_texel) {
    const Colour& light = kCases[i_texel].light;
    const std::array<float, kChannels> values = {
        light.red * kWhite, light.green * kWhite, light.blue * kWhite, 1.0F};
    for (UINT i_channel = 0; i_channel < kChannels; ++i_channel) {
      halves[(i_texel * kChannels) + i_channel] =
          DirectX::PackedVector::XMConvertFloatToHalf(values[i_channel]);
    }
  }

  D3D11_TEXTURE2D_DESC description{};
  description.Width = kTexels;
  description.Height = 1;
  description.MipLevels = 1;
  description.ArraySize = 1;
  description.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
  description.SampleDesc.Count = 1;
  description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
  D3D11_SUBRESOURCE_DATA data{};
  data.pSysMem = halves.data();
  data.SysMemPitch = sizeof(halves);
  winrt::com_ptr<ID3D11Texture2D> source;
  winrt::check_hresult(
      device->CreateTexture2D(&description, &data, source.put()));
  return source;
}

}  // namespace

bool ToneMapsToSdr() {
  winrt::com_ptr<ID3D11Device> device;
  winrt::com_ptr<ID3D11DeviceContext> context;
  winrt::check_hresult(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                                         0, nullptr, 0, D3D11_SDK_VERSION,
                                         device.put(), nullptr, context.put()));
  capture::ToneMapper mapper(device.get(), kWhite);
  const winrt::com_ptr<ID3D11Texture2D> mapped =
      mapper.Map(Source(device.get()).get());

  D3D11_TEXTURE2D_DESC description{};
  mapped->GetDesc(&description);
  description.Usage = D3D11_USAGE_STAGING;
  description.BindFlags = 0;
  description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
  winrt::com_ptr<ID3D11Texture2D> staging;
  winrt::check_hresult(
      device->CreateTexture2D(&description, nullptr, staging.put()));
  context->CopyResource(staging.get(), mapped.get());
  D3D11_MAPPED_SUBRESOURCE memory{};
  winrt::check_hresult(
      context->Map(staging.get(), 0, D3D11_MAP_READ, 0, &memory));
  std::array<Texel, kTexels> seen{};
  std::memcpy(seen.data(), memory.pData, sizeof(seen));
  context->Unmap(staging.get(), 0);

  bool is_right = true;
  for (UINT i_texel = 0; i_texel < kTexels; ++i_texel) {
    const Texel& texel = seen[i_texel];
    const bool is_expected = IsNear(texel, kCases[i_texel].expected);
    if (!is_expected) {
      std::printf("FAILED: tone map %u gave %d %d %d\n", i_texel, texel[0],
                  texel[1], texel[2]);
    }

    is_right = is_right && is_expected;
  }

  return is_right;
}

}  // namespace capture_test
