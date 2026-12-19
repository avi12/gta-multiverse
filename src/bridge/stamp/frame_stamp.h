// Which host frame a peer's picture shows, painted into the picture itself: the
// game's plugin draws the frame id's low bits as black and white cells in the
// bottom left corner, and whoever publishes the picture reads and covers them.
// Exact, where matching by time could only guess.

#ifndef BRIDGE_STAMP_FRAME_STAMP_H_
#define BRIDGE_STAMP_FRAME_STAMP_H_

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "bridge/protocol.h"

namespace bridge {

inline constexpr int kStampValueBits = 16;
// The value's bits, then their opposites, so that scenery is not read as one.
inline constexpr int kStampCells = kStampValueBits * 2;
// A cell's size as parts of the picture.
inline constexpr float kStampCellWidth = 1.0F / 256.0F;
inline constexpr float kStampCellHeight = 1.0F / 90.0F;

// Whether cell `i_cell` of `frame_id`'s stamp is white. Cells run rightwards
// from the left edge along the bottom.
constexpr bool IsStampCellLit(std::uint64_t frame_id, int i_cell) {
  const bool is_bit_set =
      ((frame_id >> static_cast<unsigned>(i_cell % kStampValueBits)) & 1U) != 0;
  const bool is_opposite = i_cell >= kStampValueBits;
  return is_bit_set != is_opposite;
}

// The stamped bits of a BGRX picture without padding, or none if it has none.
inline std::optional<std::uint16_t> ReadStamp(const std::byte* pixels,
                                              std::uint32_t width,
                                              std::uint32_t height) {
  constexpr std::byte kLit{0x80};
  const auto row = static_cast<std::size_t>(static_cast<float>(height) *
                                            (1.0F - (kStampCellHeight / 2.0F)));
  std::uint32_t cells = 0;
  for (int i_cell = 0; i_cell < kStampCells; ++i_cell) {
    const auto column =
        static_cast<std::size_t>(static_cast<float>(width) * kStampCellWidth *
                                 (static_cast<float>(i_cell) + 0.5F));
    // Green, the middle byte, is what the eye and the tone map keep best.
    const std::size_t offset = ((row * width) + column) * kBytesPerPixel + 1;
    const bool is_lit = pixels[offset] > kLit;
    cells |= (is_lit ? 1U : 0U) << static_cast<unsigned>(i_cell);
  }

  constexpr std::uint32_t kValueMask = (1U << kStampValueBits) - 1U;
  const std::uint32_t value = cells & kValueMask;
  const bool is_stamp = (cells >> kStampValueBits) == (value ^ kValueMask);
  if (!is_stamp) {
    return std::nullopt;
  }

  return static_cast<std::uint16_t>(value);
}

// Covers the stamp with the rows just above it.
inline void HideStamp(std::byte* pixels, std::uint32_t width,
                      std::uint32_t height) {
  const auto rows = static_cast<std::uint32_t>(static_cast<float>(height) *
                                               kStampCellHeight) +
                    2U;
  const auto columns =
      static_cast<std::uint32_t>(static_cast<float>(width) * kStampCellWidth *
                                 static_cast<float>(kStampCells)) +
      2U;
  const std::size_t pitch = std::size_t{width} * kBytesPerPixel;
  for (std::uint32_t i = 0; i < rows; ++i) {
    std::byte* to = pixels + (pitch * (height - rows + i));
    std::copy_n(to - (pitch * rows), std::size_t{columns} * kBytesPerPixel, to);
  }
}

// The newest frame id up to `latest` that ends in `stamp`.
constexpr std::uint64_t StampedFrame(std::uint64_t latest,
                                     std::uint16_t stamp) {
  constexpr std::uint64_t kValueMask = (1U << kStampValueBits) - 1U;
  return latest - ((latest - stamp) & kValueMask);
}

}  // namespace bridge

#endif  // BRIDGE_STAMP_FRAME_STAMP_H_
