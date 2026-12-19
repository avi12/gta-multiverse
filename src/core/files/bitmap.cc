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

}  // namespace multiverse::core
