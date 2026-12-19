// Upload and readback buffers with their row-pitch copies.
#include "bridge/d3d12_transfer.h"

#include <d3d12.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "bridge/protocol.h"

namespace bridge {
namespace {

D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* resource,
                                  D3D12_RESOURCE_STATES before,
                                  D3D12_RESOURCE_STATES after) {
  D3D12_RESOURCE_BARRIER barrier{};
  barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  barrier.Transition.pResource = resource;
  barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  barrier.Transition.StateBefore = before;
  barrier.Transition.StateAfter = after;
  return barrier;
}

D3D12_TEXTURE_COPY_LOCATION TextureLocation(ID3D12Resource* texture) {
  D3D12_TEXTURE_COPY_LOCATION location{};
  location.pResource = texture;
  location.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
  return location;
}

D3D12_TEXTURE_COPY_LOCATION BufferLocation(
    ID3D12Resource* buffer,
    const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& footprint) {
  D3D12_TEXTURE_COPY_LOCATION location{};
  location.pResource = buffer;
  location.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
  location.PlacedFootprint = footprint;
  return location;
}

}  // namespace

HRESULT D3d12Transfer::Create(ID3D12Device* device, std::uint32_t width,
                              std::uint32_t height) {
  const bool is_too_big = width > kMaxWidth || height > kMaxHeight;
  if (is_too_big) {
    return E_INVALIDARG;
  }

  width_ = width;
  height_ = height;
  D3D12_RESOURCE_DESC description{};
  description.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  description.Width = width;
  description.Height = height;
  description.DepthOrArraySize = 1;
  description.MipLevels = 1;
  description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
  description.SampleDesc.Count = 1;
  const D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_DEFAULT};
  const HRESULT result = device->CreateCommittedResource(
      &heap, D3D12_HEAP_FLAG_NONE, &description,
      D3D12_RESOURCE_STATE_COPY_SOURCE, nullptr, IID_PPV_ARGS(&texture_));
  if (FAILED(result)) {
    return result;
  }

  device->GetCopyableFootprints(&description, 0, 1, 0, &footprint_, nullptr,
                                nullptr, &buffer_bytes_);
  return CreateBuffers(device);
}

HRESULT D3d12Transfer::CreateBuffers(ID3D12Device* device) {
  D3D12_RESOURCE_DESC description{};
  description.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  description.Width = buffer_bytes_;
  description.Height = 1;
  description.DepthOrArraySize = 1;
  description.MipLevels = 1;
  description.SampleDesc.Count = 1;
  description.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

  D3D12_HEAP_PROPERTIES heap{.Type = D3D12_HEAP_TYPE_UPLOAD};
  const HRESULT result = device->CreateCommittedResource(
      &heap, D3D12_HEAP_FLAG_NONE, &description,
      D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&upload_));
  if (FAILED(result)) {
    return result;
  }

  heap.Type = D3D12_HEAP_TYPE_READBACK;
  return device->CreateCommittedResource(
      &heap, D3D12_HEAP_FLAG_NONE, &description, D3D12_RESOURCE_STATE_COPY_DEST,
      nullptr, IID_PPV_ARGS(&readback_));
}

HRESULT D3d12Transfer::RecordUpload(ID3D12GraphicsCommandList* list,
                                    const std::byte* pixels) {
  void* mapped = nullptr;
  const D3D12_RANGE nothing_read{};
  const HRESULT result = upload_->Map(0, &nothing_read, &mapped);
  if (FAILED(result)) {
    return result;
  }

  const std::size_t row_bytes = std::size_t{width_} * kBytesPerPixel;
  std::byte* row = static_cast<std::byte*>(mapped);
  for (std::uint32_t i_row = 0; i_row < height_; ++i_row) {
    std::memcpy(row, pixels + (i_row * row_bytes), row_bytes);
    row += footprint_.Footprint.RowPitch;
  }

  upload_->Unmap(0, nullptr);

  const D3D12_RESOURCE_BARRIER to_destination =
      Transition(texture_.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE,
                 D3D12_RESOURCE_STATE_COPY_DEST);
  list->ResourceBarrier(1, &to_destination);
  const D3D12_TEXTURE_COPY_LOCATION target = TextureLocation(texture_.Get());
  const D3D12_TEXTURE_COPY_LOCATION source =
      BufferLocation(upload_.Get(), footprint_);
  list->CopyTextureRegion(&target, 0, 0, 0, &source, nullptr);
  const D3D12_RESOURCE_BARRIER to_source =
      Transition(texture_.Get(), D3D12_RESOURCE_STATE_COPY_DEST,
                 D3D12_RESOURCE_STATE_COPY_SOURCE);
  list->ResourceBarrier(1, &to_source);
  return S_OK;
}

void D3d12Transfer::RecordReadback(ID3D12GraphicsCommandList* list,
                                   ID3D12Resource* source) {
  const D3D12_TEXTURE_COPY_LOCATION target =
      BufferLocation(readback_.Get(), footprint_);
  const D3D12_TEXTURE_COPY_LOCATION origin = TextureLocation(source);
  list->CopyTextureRegion(&target, 0, 0, 0, &origin, nullptr);
}

HRESULT D3d12Transfer::FinishReadback(std::byte* pixels) {
  void* mapped = nullptr;
  const HRESULT result = readback_->Map(0, nullptr, &mapped);
  if (FAILED(result)) {
    return result;
  }

  const std::size_t row_bytes = std::size_t{width_} * kBytesPerPixel;
  const std::byte* row = static_cast<const std::byte*>(mapped);
  for (std::uint32_t i_row = 0; i_row < height_; ++i_row) {
    std::memcpy(pixels + (i_row * row_bytes), row, row_bytes);
    row += footprint_.Footprint.RowPitch;
  }

  const D3D12_RANGE nothing_written{};
  readback_->Unmap(0, &nothing_written);
  return S_OK;
}

}  // namespace bridge
