// The x64 stand-in for GTA V: uploads the host's picture to a D3D12 texture,
// reads that texture back and publishes it, so a bit-exact echo proves both
// copies.
#include <d3d12.h>
#include <windows.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string>

#include "bridge/channel.h"
#include "bridge/d3d12_transfer.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "bridge_test/report.h"
#include "bridge_test/roles.h"

namespace bridge_test {
namespace {

using Microsoft::WRL::ComPtr;

class Gpu {
 public:
  bool Create() {
    if (!Check(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0,
                                 IID_PPV_ARGS(&device_)),
               "D3D12CreateDevice")) {
      return false;
    }

    const D3D12_COMMAND_QUEUE_DESC description{};
    fence_event_.reset(CreateEventW(nullptr, FALSE, FALSE, nullptr));
    return Check(
               device_->CreateCommandQueue(&description, IID_PPV_ARGS(&queue_)),
               "CreateCommandQueue") &&
           Check(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                                 IID_PPV_ARGS(&allocator_)),
                 "CreateCommandAllocator") &&
           Check(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT,
                                            allocator_.Get(), nullptr,
                                            IID_PPV_ARGS(&list_)),
                 "CreateCommandList") &&
           Check(list_->Close(), "Close") &&
           Check(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE,
                                      IID_PPV_ARGS(&fence_)),
                 "CreateFence") &&
           Check(transfer_.Create(device_.Get(), kWidth, kHeight),
                 "D3d12Transfer::Create");
  }

  bool Echo(const std::byte* incoming, std::byte* outgoing) {
    const bool is_recorded =
        Check(allocator_->Reset(), "allocator Reset") &&
        Check(list_->Reset(allocator_.Get(), nullptr), "list Reset") &&
        Check(transfer_.RecordUpload(list_.Get(), incoming), "RecordUpload");
    if (!is_recorded) {
      return false;
    }

    transfer_.RecordReadback(list_.Get(), transfer_.Texture());
    if (!Check(list_->Close(), "Close")) {
      return false;
    }

    ID3D12CommandList* const lists[] = {list_.Get()};
    queue_->ExecuteCommandLists(1, lists);
    ++fence_value_;
    const bool is_submitted =
        Check(queue_->Signal(fence_.Get(), fence_value_), "Signal") &&
        Check(fence_->SetEventOnCompletion(fence_value_, fence_event_.get()),
              "SetEventOnCompletion");
    if (!is_submitted) {
      return false;
    }

    const bool is_done =
        WaitForSingleObject(fence_event_.get(), kTimeoutMs) == WAIT_OBJECT_0;
    if (!is_done) {
      return Fail("the D3D12 queue did not finish");
    }

    return Check(transfer_.FinishReadback(outgoing), "FinishReadback");
  }

 private:
  ComPtr<ID3D12Device> device_;
  ComPtr<ID3D12CommandQueue> queue_;
  ComPtr<ID3D12CommandAllocator> allocator_;
  ComPtr<ID3D12GraphicsCommandList> list_;
  ComPtr<ID3D12Fence> fence_;
  bridge::UniqueHandle fence_event_;
  std::uint64_t fence_value_ = 0;
  bridge::D3d12Transfer transfer_;
};

struct Timings {
  Samples delivery;
  Samples gpu;
};

// Takes the host's next picture and publishes its echo.
bool EchoOne(const bridge::SharedRegion& region, Gpu& gpu,
             std::uint64_t frame_id, Timings& timings) {
  bridge::Channel& incoming = region.ChannelOf(bridge::Side::kHost);
  bridge::Channel& outgoing = region.ChannelOf(bridge::Side::kPeer);
  if (!region.Wait(bridge::Side::kHost, kTimeoutMs)) {
    return Fail("no picture from the host");
  }

  const std::optional<std::uint32_t> slot = bridge::AcquirePicture(incoming);
  if (!slot) {
    return Fail("the host signalled without a picture");
  }

  const bridge::PictureInfo info = incoming.pictures[*slot];
  const std::optional<bridge::Pose> pose = bridge::ReadPose(incoming);
  const bool is_expected = info.frame_id == frame_id && pose &&
                           IsPoseOf(*pose, frame_id) && info.width == kWidth &&
                           info.height == kHeight;
  if (!is_expected) {
    return Fail("wrong pose or picture at host frame " +
                std::to_string(info.frame_id));
  }

  const bool is_timed = frame_id > kWarmupFrames;
  if (is_timed) {
    timings.delivery.Add(MillisecondsSince(info.timestamp_ticks));
  }

  const std::uint32_t target = bridge::BeginPicture(outgoing);
  const std::uint64_t start = Ticks();
  if (!gpu.Echo(region.Pixels(bridge::Side::kHost, *slot),
                region.Pixels(bridge::Side::kPeer, target))) {
    return false;
  }

  if (is_timed) {
    timings.gpu.Add(MillisecondsSince(start));
  }

  bridge::ReleasePicture(incoming);
  bridge::WritePose(outgoing, MakePose(frame_id));
  Publish(region, bridge::Side::kPeer, target,
          {.frame_id = frame_id, .answered_frame_id = frame_id});
  return true;
}

// Echoes every lockstep picture until the last one.
bool EchoFrames(const bridge::SharedRegion& region, Gpu& gpu) {
  Timings timings;
  for (std::uint64_t i_frame = 1; i_frame <= kFrames; ++i_frame) {
    if (!EchoOne(region, gpu, i_frame, timings)) {
      return false;
    }
  }

  std::printf("x64 peer:\n");
  timings.delivery.Print("publish to receive (x86 -> x64)");
  timings.gpu.Print("D3D12 upload + readback");
  return true;
}

}  // namespace

int RunPeer(const std::wstring& region_name) {
  bridge::SharedRegion region;
  std::string error;
  if (!region.Open(region_name, error)) {
    Fail(error);
    return 1;
  }

  Gpu gpu;
  if (!gpu.Create()) {
    return 1;
  }

  region.ChannelOf(bridge::Side::kPeer)
      .writer_process_id.store(GetCurrentProcessId());
  region.Signal(bridge::Side::kPeer);
  const bool is_passed =
      EchoFrames(region, gpu) && RunStress(region, bridge::Side::kPeer);
  return is_passed ? 0 : 1;
}

}  // namespace bridge_test
