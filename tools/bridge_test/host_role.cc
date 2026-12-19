// The x86 stand-in for San Andreas: a plain D3D9 device on a window that is
// never shown. It renders, sends, and checks the picture that comes back.
#include <d3d9.h>
#include <windows.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "bridge/channel.h"
#include "bridge/d3d9_transfer.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "bridge_test/report.h"
#include "bridge_test/roles.h"

namespace bridge_test {
namespace {

using Microsoft::WRL::ComPtr;

// A corner block in another colour catches flipped or mis-pitched rows.
constexpr LONG kMarkSize = 64;
constexpr std::uint32_t kColourMask = 0x00FFFFFF;
constexpr std::uint32_t kColourStep = 0x00030507;

std::uint32_t ColourOf(std::uint64_t frame_id) {
  return (static_cast<std::uint32_t>(frame_id) * kColourStep) & kColourMask;
}

std::uint32_t PixelAt(const std::byte* pixels, std::size_t x, std::size_t y) {
  std::uint32_t pixel = 0;
  std::memcpy(&pixel, pixels + (y * kPitch) + (x * bridge::kBytesPerPixel),
              sizeof(pixel));
  return pixel & kColourMask;
}

bool IsPictureOf(const std::byte* pixels, std::uint64_t frame_id) {
  const std::uint32_t colour = ColourOf(frame_id);
  const std::uint32_t mark = ~colour & kColourMask;
  return PixelAt(pixels, 0, 0) == mark &&
         PixelAt(pixels, kMarkSize, 0) == colour &&
         PixelAt(pixels, 0, kMarkSize) == colour &&
         PixelAt(pixels, kWidth / 2, kHeight / 2) == colour &&
         PixelAt(pixels, kWidth - 1, kHeight - 1) == colour;
}

struct Timings {
  Samples capture;
  Samples delivery;
  Samples upload;
  Samples round_trip;
};

class Host {
 public:
  Host() = default;
  Host(const Host&) = delete;
  Host& operator=(const Host&) = delete;
  Host(Host&&) = delete;
  Host& operator=(Host&&) = delete;
  ~Host() {
    const bool has_window = window_ != nullptr;
    if (has_window) {
      DestroyWindow(window_);
    }
  }

  bool Create() {
    window_ = CreateWindowExW(0, L"STATIC", L"bridge_test", WS_POPUP, 0, 0, 1,
                              1, nullptr, nullptr, nullptr, nullptr);
    direct3d_.Attach(Direct3DCreate9(D3D_SDK_VERSION));
    const bool is_started = window_ != nullptr && direct3d_ != nullptr;
    if (!is_started) {
      return Fail("no window or Direct3D 9");
    }

    D3DPRESENT_PARAMETERS parameters{.BackBufferWidth = 1,
                                     .BackBufferHeight = 1,
                                     .SwapEffect = D3DSWAPEFFECT_DISCARD,
                                     .Windowed = TRUE};
    return Check(direct3d_->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL,
                                         window_,
                                         D3DCREATE_HARDWARE_VERTEXPROCESSING,
                                         &parameters, &device_),
                 "CreateDevice") &&
           Check(device_->CreateRenderTarget(kWidth, kHeight, D3DFMT_X8R8G8B8,
                                             D3DMULTISAMPLE_NONE, 0, FALSE,
                                             &scene_, nullptr),
                 "CreateRenderTarget") &&
           Check(transfer_.Create(device_.Get(), kWidth, kHeight),
                 "D3d9Transfer::Create");
  }

  // Why pictures are copied: only a D3D9Ex device shares textures.
  void ReportSharing() const {
    ComPtr<IDirect3DTexture9> texture;
    HANDLE shared = nullptr;
    const HRESULT result = device_->CreateTexture(
        kWidth, kHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
        D3DPOOL_DEFAULT, &texture, &shared);
    std::printf("plain D3D9 shared texture: 0x%08lX (%s)\n",
                static_cast<unsigned long>(result),
                SUCCEEDED(result) ? "supported" : "not supported");
  }

  bool Render(std::uint64_t frame_id) {
    const std::uint32_t colour = ColourOf(frame_id);
    const D3DRECT mark{0, 0, kMarkSize, kMarkSize};
    return Check(device_->SetRenderTarget(0, scene_.Get()),
                 "SetRenderTarget") &&
           Check(device_->Clear(0, nullptr, D3DCLEAR_TARGET, colour, 1.0F, 0),
                 "Clear") &&
           Check(device_->Clear(1, &mark, D3DCLEAR_TARGET,
                                ~colour & kColourMask, 1.0F, 0),
                 "Clear");
  }

  // Renders a frame and publishes its pose and picture.
  bool Send(const bridge::SharedRegion& region, std::uint64_t frame_id,
            Timings& timings) {
    bridge::Channel& outgoing = region.ChannelOf(bridge::Side::kHost);
    if (!Render(frame_id)) {
      return false;
    }

    const std::uint64_t start = Ticks();
    bridge::WritePose(outgoing, MakePose(frame_id));
    const std::uint32_t slot = bridge::BeginPicture(outgoing);
    if (!Check(transfer_.Capture(scene_.Get(),
                                 region.Pixels(bridge::Side::kHost, slot)),
               "Capture")) {
      return false;
    }

    const bool is_timed = frame_id > kWarmupFrames;
    if (is_timed) {
      timings.capture.Add(MillisecondsSince(start));
    }

    Publish(region, bridge::Side::kHost, slot, {.frame_id = frame_id});
    return true;
  }

  // Waits for the echo of a frame, checks it and uploads it.
  bool Receive(const bridge::SharedRegion& region, std::uint64_t frame_id,
               Timings& timings) {
    bridge::Channel& incoming = region.ChannelOf(bridge::Side::kPeer);
    if (!region.Wait(bridge::Side::kPeer, kTimeoutMs)) {
      return Fail("no answer from the peer");
    }

    const std::optional<std::uint32_t> answer =
        bridge::AcquirePicture(incoming);
    if (!answer) {
      return Fail("the peer signalled without a picture");
    }

    const bridge::PictureInfo info = incoming.pictures[*answer];
    const std::byte* pixels = region.Pixels(bridge::Side::kPeer, *answer);
    const std::optional<bridge::Pose> pose = bridge::ReadPose(incoming);
    const bool is_echo = info.answered_frame_id == frame_id && pose &&
                         IsPoseOf(*pose, frame_id) &&
                         IsPictureOf(pixels, frame_id);
    if (!is_echo) {
      return Fail("wrong answer to frame " + std::to_string(frame_id));
    }

    const bool is_timed = frame_id > kWarmupFrames;
    if (is_timed) {
      timings.delivery.Add(MillisecondsSince(info.timestamp_ticks));
    }

    const std::uint64_t start = Ticks();
    if (!Check(transfer_.Upload(pixels), "Upload")) {
      return false;
    }

    if (is_timed) {
      timings.upload.Add(MillisecondsSince(start));
    }

    bridge::ReleasePicture(incoming);
    return true;
  }

  // Reads the uploaded texture back to prove the last upload reached it.
  bool VerifyTexture(std::uint64_t frame_id) {
    ComPtr<IDirect3DSurface9> level;
    std::vector<std::byte> pixels(bridge::kSlotBytes);
    const bool is_read_back =
        Check(transfer_.Texture()->GetSurfaceLevel(0, &level),
              "GetSurfaceLevel") &&
        Check(transfer_.Capture(level.Get(), pixels.data()), "Capture");
    if (!is_read_back) {
      return false;
    }

    return IsPictureOf(pixels.data(), frame_id) ||
           Fail("the uploaded texture differs from the picture");
  }

 private:
  HWND window_ = nullptr;
  ComPtr<IDirect3D9> direct3d_;
  ComPtr<IDirect3DDevice9> device_;
  ComPtr<IDirect3DSurface9> scene_;
  bridge::D3d9Transfer transfer_;
};

// Starts the x64 process with our output and no window of its own.
bridge::UniqueHandle StartPeer(const std::wstring& path,
                               const std::wstring& region_name) {
  std::wstring command = L"\"" + path + L"\" peer " + region_name;
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  startup.dwFlags = STARTF_USESTDHANDLES;
  startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
  startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
  SetHandleInformation(startup.hStdOutput, HANDLE_FLAG_INHERIT,
                       HANDLE_FLAG_INHERIT);
  PROCESS_INFORMATION process{};
  const bool is_started =
      CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, TRUE,
                     CREATE_NO_WINDOW, nullptr, nullptr, &startup,
                     &process) != FALSE;
  if (!is_started) {
    return nullptr;
  }

  CloseHandle(process.hThread);
  return bridge::UniqueHandle(process.hProcess);
}

bool DriveFrames(const bridge::SharedRegion& region, Host& host) {
  Timings timings;
  for (std::uint64_t i_frame = 1; i_frame <= kFrames; ++i_frame) {
    const std::uint64_t start = Ticks();
    const bool is_exchanged = host.Send(region, i_frame, timings) &&
                              host.Receive(region, i_frame, timings);
    if (!is_exchanged) {
      return false;
    }

    const bool is_timed = i_frame > kWarmupFrames;
    if (is_timed) {
      timings.round_trip.Add(MillisecondsSince(start));
    }
  }

  if (!host.VerifyTexture(kFrames)) {
    return false;
  }

  std::printf("x86 host, %ux%u, %llu lockstep frames:\n", kWidth, kHeight,
              static_cast<unsigned long long>(kFrames - kWarmupFrames));
  timings.capture.Print("D3D9 readback into shared memory");
  timings.delivery.Print("publish to receive (x64 -> x86)");
  timings.upload.Print("D3D9 upload from shared memory");
  timings.round_trip.Print("full round trip incl. render");
  return true;
}

}  // namespace

int RunHost(const std::wstring& peer_path) {
  // Named after this process, so two test runs never share a region.
  const std::wstring region_name = L"Local\\gta_multiverse_bridge_test_" +
                                   std::to_wstring(GetCurrentProcessId());
  bridge::SharedRegion region;
  std::string error;
  if (!region.Open(region_name, error)) {
    Fail(error);
    return 1;
  }

  Host host;
  if (!host.Create()) {
    return 1;
  }

  host.ReportSharing();
  const bridge::UniqueHandle peer = StartPeer(peer_path, region_name);
  if (!peer) {
    Fail("cannot start the peer: " + std::to_string(GetLastError()));
    return 1;
  }

  region.ChannelOf(bridge::Side::kHost)
      .writer_process_id.store(GetCurrentProcessId());
  const bool is_passed = region.Wait(bridge::Side::kPeer, kTimeoutMs) &&
                         DriveFrames(region, host) &&
                         RunStress(region, bridge::Side::kHost);
  DWORD peer_code = 1;
  const bool has_peer_passed =
      WaitForSingleObject(peer.get(), kTimeoutMs) == WAIT_OBJECT_0 &&
      GetExitCodeProcess(peer.get(), &peer_code) != FALSE && peer_code == 0;
  if (!has_peer_passed) {
    // Our own child, so it cannot outlive the test.
    TerminateProcess(peer.get(), 1);
  }

  const bool is_all_passed = is_passed && has_peer_passed;
  std::printf("%s\n", is_all_passed ? "PASS" : "FAIL");
  return is_all_passed ? 0 : 1;
}

}  // namespace bridge_test
