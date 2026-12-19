// The capture helper: publishes a window's picture as the bridge peer's until
// the window's process exits.
//
// `multiverse_capture [--pid N | --exe NAME] [--name REGION] [--wait SECONDS]`
// `[--pose-delay MS]`
#include <d3d11.h>
#include <windows.h>
#include <winrt/base.h>

#include <cstdio>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>

#include "bridge/protocol.h"
#include "bridge/region_name.h"
#include "bridge/shared_region.h"
#include "capture/publisher.h"
#include "capture/scaler.h"
#include "capture/target.h"
#include "capture/window_capture.h"

namespace capture {
namespace {

constexpr DWORD kPollMs = 4;
constexpr DWORD kFindMs = 100;
constexpr ULONGLONG kMsPerSecond = 1000;
constexpr ULONGLONG kDefaultWaitSeconds = 30;
// About two frames of a game at 60 fps, from its camera to its window.
constexpr DWORD kDefaultPoseDelayMs = 33;
constexpr int kDecimal = 10;

// To stderr and `capture.log` beside the executable.
void Log(const std::string& message) {
  std::fprintf(stderr, "capture: %s\n", message.c_str());
  wchar_t path[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::ofstream file(
      std::filesystem::path(path).replace_filename("capture.log"),
      std::ios::app);
  file << GetCurrentProcessId() << ": " << message << '\n';
}

struct Options {
  Query query;
  std::wstring region = bridge::kRegionName;
  // How long after the camera takes a pose the window shows it.
  DWORD pose_delay_ms = kDefaultPoseDelayMs;
  // How long to wait for the window to appear.
  ULONGLONG wait_seconds = kDefaultWaitSeconds;
};

std::optional<Options> Parse(int argument_count, wchar_t* const* arguments) {
  Options options;
  for (int i = 1; i < argument_count; i += 2) {
    const std::wstring name = arguments[i];
    const bool has_value = i + 1 < argument_count;
    if (!has_value) {
      return std::nullopt;
    }

    const wchar_t* value = arguments[i + 1];
    const bool is_pid = name == L"--pid";
    const bool is_executable = name == L"--exe";
    const bool is_region = name == L"--name";
    const bool is_delay = name == L"--pose-delay";
    const bool is_wait = name == L"--wait";
    if (is_pid) {
      options.query.process_id = std::wcstoul(value, nullptr, kDecimal);
    } else if (is_executable) {
      options.query.executable = value;
    } else if (is_region) {
      options.region = value;
    } else if (is_delay) {
      options.pose_delay_ms = std::wcstoul(value, nullptr, kDecimal);
    } else if (is_wait) {
      options.wait_seconds = std::wcstoull(value, nullptr, kDecimal);
    } else {
      return std::nullopt;
    }
  }

  return options;
}

std::optional<Target> AwaitTarget(const Options& options) {
  const ULONGLONG deadline =
      GetTickCount64() + (options.wait_seconds * kMsPerSecond);
  std::optional<Target> target = FindTarget(options.query);
  bool is_waiting = !target;
  while (is_waiting) {
    Sleep(kFindMs);
    target = FindTarget(options.query);
    is_waiting = !target && GetTickCount64() < deadline;
  }

  return target;
}

winrt::com_ptr<ID3D11Device> CreateDevice() {
  winrt::com_ptr<ID3D11Device> device;
  winrt::check_hresult(D3D11CreateDevice(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
      static_cast<UINT>(D3D11_CREATE_DEVICE_BGRA_SUPPORT) |
          static_cast<UINT>(D3D11_CREATE_DEVICE_VIDEO_SUPPORT),
      nullptr, 0, D3D11_SDK_VERSION, device.put(), nullptr, nullptr));
  return device;
}

// A window that closes under a living process (games recreate theirs) is
// looked for again.
void Recover(Target& target, const Query& query, ID3D11Device* device,
             std::optional<WindowCapture>& session) {
  const bool is_open = IsWindow(target.window) != FALSE;
  if (is_open) {
    return;
  }

  Sleep(kFindMs);
  const std::optional<Target> next = FindTarget(query);
  if (next) {
    target = *next;
    session.emplace(device, target.window);
  }
}

void PublishWaiting(WindowCapture& session, Scaler& scaler,
                    Publisher& publisher) {
  const Frame frame = session.Take();
  if (frame.frame) {
    publisher.Publish(scaler, frame);
  }
}

// Publishes until the process exits.
void Follow(HANDLE process, Target target, const Query& query,
            Publisher& publisher) {
  const winrt::com_ptr<ID3D11Device> device = CreateDevice();
  Scaler scaler(device.get());
  std::optional<WindowCapture> session;
  session.emplace(device.get(), target.window);
  const std::optional<float> white = session->HdrWhite();
  Log(white ? "HDR display, tone mapping with white " + std::to_string(*white)
            : std::string("SDR display"));
  while (true) {
    const HANDLE events[] = {process, session->Arrived()};
    const DWORD woken = WaitForMultipleObjects(2, events, FALSE, kPollMs);
    const bool is_exited = woken == WAIT_OBJECT_0;
    if (is_exited) {
      return;
    }

    publisher.SamplePose();
    const bool has_frame = woken == WAIT_OBJECT_0 + 1;
    if (has_frame) {
      PublishWaiting(*session, scaler, publisher);
    }

    publisher.KeepAlive(scaler);
    Recover(target, query, device.get(), session);
  }
}

bool Relay(const Options& options, const bridge::SharedRegion& region) {
  const std::optional<Target> target = AwaitTarget(options);
  if (!target) {
    Log("no window of " +
        (options.query.process_id != 0
             ? "process " + std::to_string(options.query.process_id)
             : winrt::to_string(options.query.executable)));
    return false;
  }

  const bridge::UniqueHandle process(
      OpenProcess(SYNCHRONIZE, FALSE, target->process_id));
  if (!process) {
    Log("cannot watch process " + std::to_string(target->process_id));
    return false;
  }

  Query same_process = options.query;
  same_process.process_id = target->process_id;
  Publisher publisher(region, options.pose_delay_ms);
  Follow(process.get(), *target, same_process, publisher);
  return true;
}

int Run(int argument_count, wchar_t* const* arguments) {
  const std::optional<Options> options = Parse(argument_count, arguments);
  if (!options) {
    Log("usage: [--pid N | --exe NAME] [--name REGION] "
        "[--wait SECONDS] [--pose-delay MS]");
    return 1;
  }

  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  bridge::SharedRegion region;
  std::string error;
  if (!region.Open(options->region, error)) {
    Log(error);
    return 1;
  }

  region.ChannelOf(bridge::Side::kPeer)
      .writer_process_id.store(GetCurrentProcessId());
  try {
    winrt::init_apartment();
    const bool is_done = Relay(*options, region);
    // Tells the host its peer has left.
    region.ChannelOf(bridge::Side::kPeer).writer_process_id.store(0);
    return is_done ? 0 : 1;
  } catch (const winrt::hresult_error& failure) {
    Log("HRESULT " + std::to_string(failure.code().value) + ": " +
        winrt::to_string(failure.message()));
    return 1;
  }
}

}  // namespace
}  // namespace capture

int wmain(int argument_count, wchar_t* const* arguments) {
  // A crash must end the process, not wait behind a dialog.
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  return capture::Run(argument_count, arguments);
}
