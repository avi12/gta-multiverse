// The x86 side's pictures on a plain D3D9 device, which cannot share textures
// across processes: a render target is read back into shared memory, and the
// peer's picture is uploaded from it into a texture.
#ifndef BRIDGE_D3D9_TRANSFER_H_
#define BRIDGE_D3D9_TRANSFER_H_

#include <d3d9.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>

namespace bridge {

// Holds D3DPOOL_DEFAULT resources: destroy it before the device is reset.
class D3d9Transfer {
 public:
  HRESULT Create(IDirect3DDevice9* device, std::uint32_t width,
                 std::uint32_t height);

  // Scales and resolves `source` to the transfer size and writes its rows to
  // `pixels`, `width * 4` bytes apart. Waits for the GPU.
  HRESULT Capture(IDirect3DSurface9* source, std::byte* pixels);

  // Puts rows of that same layout into Texture().
  HRESULT Upload(const std::byte* pixels);

  [[nodiscard]] IDirect3DTexture9* Texture() const {
    return texture_.Get();
  }

 private:
  Microsoft::WRL::ComPtr<IDirect3DDevice9> device_;
  Microsoft::WRL::ComPtr<IDirect3DSurface9> resolved_;
  Microsoft::WRL::ComPtr<IDirect3DSurface9> readback_;
  Microsoft::WRL::ComPtr<IDirect3DSurface9> staging_;
  Microsoft::WRL::ComPtr<IDirect3DTexture9> texture_;
  std::uint32_t width_ = 0;
  std::uint32_t height_ = 0;
};

}  // namespace bridge

#endif  // BRIDGE_D3D9_TRANSFER_H_
