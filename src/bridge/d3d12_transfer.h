// The x64 side's pictures on D3D12: records the upload of the host's picture
// into a texture and the readback of a rendered one into a command list.
#ifndef BRIDGE_D3D12_TRANSFER_H_
#define BRIDGE_D3D12_TRANSFER_H_

#include <d3d12.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>

namespace bridge {

class D3d12Transfer {
 public:
  HRESULT Create(ID3D12Device* device, std::uint32_t width,
                 std::uint32_t height);

  // Copies `pixels` (rows `width * 4` apart) to the upload buffer and records
  // the copy into Texture(), which rests in COPY_SOURCE.
  HRESULT RecordUpload(ID3D12GraphicsCommandList* list,
                       const std::byte* pixels);

  // Records the readback of a B8G8R8A8 texture of the transfer size that is in
  // COPY_SOURCE.
  void RecordReadback(ID3D12GraphicsCommandList* list, ID3D12Resource* source);

  // Once the list has run on the GPU, writes the readback's rows to `pixels`.
  HRESULT FinishReadback(std::byte* pixels);

  [[nodiscard]] ID3D12Resource* Texture() const {
    return texture_.Get();
  }

 private:
  HRESULT CreateBuffers(ID3D12Device* device);

  Microsoft::WRL::ComPtr<ID3D12Resource> texture_;
  Microsoft::WRL::ComPtr<ID3D12Resource> upload_;
  Microsoft::WRL::ComPtr<ID3D12Resource> readback_;
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint_{};
  std::uint64_t buffer_bytes_ = 0;
  std::uint32_t width_ = 0;
  std::uint32_t height_ = 0;
};

}  // namespace bridge

#endif  // BRIDGE_D3D12_TRANSFER_H_
