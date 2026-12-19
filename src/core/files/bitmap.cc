// Writes captured pixels as an uncompressed BMP file.

#include "core/files/bitmap.h"

#include <fstream>

namespace multiverse::core {
namespace {

constexpr WORD kBitmapMagic = 0x4D42;  // "BM"
constexpr WORD kBitsPerPixel = 32;
constexpr DWORD kBytesPerPixel = kBitsPerPixel / 8;

void Append(std::ofstream& file, const void* bytes, std::streamsize size) {
  file.write(static_cast<const char*>(bytes), size);
}

}  // namespace

bool WriteBitmap(const std::filesystem::path& path, const Pixels& pixels) {
  std::ofstream file(path, std::ios::binary);
  if (!file) {
    return false;
  }
  const DWORD row_bytes = pixels.width * kBytesPerPixel;
  BITMAPINFOHEADER info = {};
  info.biSize = sizeof(info);
  info.biWidth = static_cast<LONG>(pixels.width);
  info.biHeight = -static_cast<LONG>(pixels.height);  // Top-down rows.
  info.biPlanes = 1;
  info.biBitCount = kBitsPerPixel;
  info.biCompression = BI_RGB;
  BITMAPFILEHEADER header = {};
  header.bfType = kBitmapMagic;
  header.bfOffBits = sizeof(header) + sizeof(info);
  header.bfSize = header.bfOffBits + row_bytes * pixels.height;
  Append(file, &header, sizeof(header));
  Append(file, &info, sizeof(info));
  const auto* row = static_cast<const char*>(pixels.bits);
  for (UINT i_row = 0; i_row < pixels.height; ++i_row, row += pixels.pitch) {
    Append(file, row, row_bytes);
  }
  return file.good();
}

bool SaveSurface(const std::filesystem::path& path, IDirect3DDevice9* device,
                 IDirect3DSurface9* source) {
  D3DSURFACE_DESC desc = {.Type = D3DRTYPE_SURFACE};
  IDirect3DSurface9* copy = nullptr;
  const bool has_copy = source != nullptr &&
                        SUCCEEDED(source->GetDesc(&desc)) &&
                        SUCCEEDED(device->CreateOffscreenPlainSurface(
                            desc.Width, desc.Height, desc.Format,
                            D3DPOOL_SYSTEMMEM, &copy, nullptr)) &&
                        SUCCEEDED(device->GetRenderTargetData(source, copy));
  D3DLOCKED_RECT lock = {};
  const bool is_locked =
      has_copy && SUCCEEDED(copy->LockRect(&lock, nullptr, D3DLOCK_READONLY));
  bool is_saved = false;
  if (is_locked) {
    is_saved =
        WriteBitmap(path, {lock.pBits, lock.Pitch, desc.Width, desc.Height});
    copy->UnlockRect();
  }
  if (copy) {
    copy->Release();
  }
  return is_saved;
}

}  // namespace multiverse::core
