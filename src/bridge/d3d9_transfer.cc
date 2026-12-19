// Readback and upload through system-memory surfaces.
#include "bridge/d3d9_transfer.h"

#include <d3d9.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "bridge/protocol.h"

namespace bridge {

HRESULT D3d9Transfer::Create(IDirect3DDevice9* device, std::uint32_t width,
                             std::uint32_t height) {
  const bool is_too_big = width > kMaxWidth || height > kMaxHeight;
  if (is_too_big) {
    return E_INVALIDARG;
  }

  device_ = device;
  width_ = width;
  height_ = height;
  HRESULT result = device->CreateRenderTarget(width, height, D3DFMT_X8R8G8B8,
                                              D3DMULTISAMPLE_NONE, 0, FALSE,
                                              &resolved_, nullptr);
  if (FAILED(result)) {
    return result;
  }

  result = device->CreateOffscreenPlainSurface(
      width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &readback_, nullptr);
  if (FAILED(result)) {
    return result;
  }

  result = device->CreateOffscreenPlainSurface(
      width, height, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &staging_, nullptr);
  if (FAILED(result)) {
    return result;
  }

  // A render target, so that it can be copied from as well as sampled.
  return device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET,
                               D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &texture_,
                               nullptr);
}

HRESULT D3d9Transfer::Capture(IDirect3DSurface9* source, std::byte* pixels) {
  HRESULT result = device_->StretchRect(source, nullptr, resolved_.Get(),
                                        nullptr, D3DTEXF_LINEAR);
  if (FAILED(result)) {
    return result;
  }

  result = device_->GetRenderTargetData(resolved_.Get(), readback_.Get());
  if (FAILED(result)) {
    return result;
  }

  D3DLOCKED_RECT locked;
  result = readback_->LockRect(&locked, nullptr, D3DLOCK_READONLY);
  if (FAILED(result)) {
    return result;
  }

  const std::size_t row_bytes = std::size_t{width_} * kBytesPerPixel;
  const std::byte* row = static_cast<const std::byte*>(locked.pBits);
  for (std::uint32_t i_row = 0; i_row < height_; ++i_row) {
    std::memcpy(pixels + (i_row * row_bytes), row, row_bytes);
    row += locked.Pitch;
  }

  return readback_->UnlockRect();
}

HRESULT D3d9Transfer::Upload(const std::byte* pixels) {
  D3DLOCKED_RECT locked;
  HRESULT result = staging_->LockRect(&locked, nullptr, 0);
  if (FAILED(result)) {
    return result;
  }

  const std::size_t row_bytes = std::size_t{width_} * kBytesPerPixel;
  std::byte* row = static_cast<std::byte*>(locked.pBits);
  for (std::uint32_t i_row = 0; i_row < height_; ++i_row) {
    std::memcpy(row, pixels + (i_row * row_bytes), row_bytes);
    row += locked.Pitch;
  }

  result = staging_->UnlockRect();
  if (FAILED(result)) {
    return result;
  }

  Microsoft::WRL::ComPtr<IDirect3DSurface9> level;
  result = texture_->GetSurfaceLevel(0, &level);
  if (FAILED(result)) {
    return result;
  }

  return device_->UpdateSurface(staging_.Get(), nullptr, level.Get(), nullptr);
}

}  // namespace bridge
