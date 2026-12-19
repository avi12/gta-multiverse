// Runs the capture helper on a window of its own and reads the pictures as the
// bridge host: `capture_test <multiverse_capture.exe>`.
#include <windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <string>
#include <vector>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/shared_region.h"
#include "capture/target_window.h"
#include "capture/tone_map_test.h"

namespace capture_test {
namespace {

constexpr DWORD kTimeoutMs = 10'000;
constexpr DWORD kFrameTimeoutMs = 2'000;
constexpr std::size_t kWarmupFrames = 30;
constexpr std::size_t kFrames = 300;
constexpr double kMicrosecondsPerMs = 1000.0;
constexpr int kColourTolerance = 6;
constexpr double kMaxMedianLatencyMs = 250.0;
constexpr double kMinFramesPerSecond = 20.0;
constexpr std::size_t kPercent99 = 99;
constexpr std::uint64_t kPoseLag = 5;
// The host's limit for an unchanged window.
constexpr DWORD kKeepAliveMs = 2'000;
constexpr int kStillPictures = 3;

bool Fail(const std::string& what) {
  std::printf("FAILED: %s\n", what.c_str());
  return false;
}

struct Child {
  bridge::UniqueHandle process;
  bridge::UniqueHandle thread;
  DWORD id = 0;
};

// A child process without a console window, in a job that ends it with us.
Child Start(HANDLE job, std::wstring command) {
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  const bool is_started =
      CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE,
                     CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, nullptr,
                     &startup, &process) != FALSE;
  if (!is_started) {
    Fail("CreateProcessW: " + std::to_string(GetLastError()));
    return {};
  }

  AssignProcessToJobObject(job, process.hProcess);
  ResumeThread(process.hThread);
  return {.process = bridge::UniqueHandle(process.hProcess),
          .thread = bridge::UniqueHandle(process.hThread),
          .id = process.dwProcessId};
}

bool ExitsWith(const bridge::UniqueHandle& process, bool is_success,
               const char* what) {
  DWORD code = 0;
  const bool is_done =
      WaitForSingleObject(process.get(), kTimeoutMs) == WAIT_OBJECT_0 &&
      GetExitCodeProcess(process.get(), &code) != FALSE;
  const bool is_expected = is_done && (code == 0) == is_success;
  return is_expected || Fail(std::string(what) +
                             (is_done ? ": exit code " + std::to_string(code)
                                      : ": did not exit"));
}

std::uint32_t PixelAt(const std::byte* pixels, std::uint32_t x,
                      std::uint32_t y) {
  std::uint32_t pixel = 0;
  const std::size_t index =
      (std::size_t{y} * bridge::kMaxWidth) + std::size_t{x};
  std::memcpy(&pixel, pixels + (index * bridge::kBytesPerPixel), sizeof(pixel));
  return pixel;
}

bool IsNear(std::uint32_t pixel, std::uint32_t colour) {
  bool is_near = true;
  for (unsigned i_channel = 0; i_channel < 3; ++i_channel) {
    const unsigned shift = i_channel * 8;
    const int difference = static_cast<int>((pixel >> shift) & 0xFFU) -
                           static_cast<int>((colour >> shift) & 0xFFU);
    is_near = is_near && std::abs(difference) <= kColourTolerance;
  }

  return is_near;
}

// The painted time, read from the middle of each block of the scaled stamp.
std::uint32_t StampOf(const std::byte* pixels) {
  constexpr std::uint32_t kBlockWidth = bridge::kMaxWidth / kStampBits;
  constexpr std::uint32_t kMiddle =
      kStampHeight * bridge::kMaxHeight / kWindowHeight / 2;
  std::uint32_t stamp = 0;
  for (std::uint32_t i = 0; i < kStampBits; ++i) {
    const std::uint32_t pixel =
        PixelAt(pixels, (i * kBlockWidth) + (kBlockWidth / 2), kMiddle);
    const bool is_set = (pixel & 0xFFU) > 0x7FU;
    stamp |= (is_set ? 1U : 0U) << i;
  }

  return stamp;
}

// The frame the test's plugin reports showing; the helper must answer it.
void Report(const bridge::SharedRegion& region, std::uint64_t frame_id) {
  bridge::Pose pose{};
  pose.frame_id = frame_id;
  bridge::WritePose(region.ChannelOf(bridge::Side::kPeer), pose);
}

std::uint64_t WriteNextPose(const bridge::SharedRegion& region) {
  static std::uint64_t frame_id = 0;
  Report(region, ++frame_id);
  return frame_id;
}

struct Results {
  std::vector<double> latencies;
  std::uint64_t first_ticks = 0;
  std::uint64_t last_ticks = 0;
};

bool ReadOne(const bridge::SharedRegion& region, Results& results) {
  bridge::Channel& channel = region.ChannelOf(bridge::Side::kPeer);
  const std::optional<std::uint32_t> slot = bridge::AcquirePicture(channel);
  if (!slot) {
    return Fail("signalled without a picture");
  }

  const bridge::PictureInfo info = channel.pictures[*slot];
  const std::byte* pixels = region.Pixels(bridge::Side::kPeer, *slot);
  const bool is_sized = info.width == bridge::kMaxWidth &&
                        info.height == bridge::kMaxHeight &&
                        info.pitch == bridge::kMaxPitch;
  const bool is_painted =
      is_sized &&
      IsNear(PixelAt(pixels, info.width / 2, info.height / 2), kBackground) &&
      IsNear(PixelAt(pixels, info.width - 1, info.height - 1), kBackground);
  if (is_painted) {
    const std::uint32_t age = MicrosecondStamp() - StampOf(pixels);
    results.latencies.push_back(age / kMicrosecondsPerMs);
    const bool is_after_warmup = results.latencies.size() == kWarmupFrames + 1;
    if (is_after_warmup) {
      results.first_ticks = info.timestamp_ticks;
    }
    results.last_ticks = info.timestamp_ticks;
  }

  const std::uint64_t pose_id = WriteNextPose(region);
  // The helper may lag behind the pose by a few frames at most.
  const bool is_answering =
      results.latencies.size() <= kWarmupFrames ||
      (info.answered_frame_id != 0 && info.answered_frame_id < pose_id &&
       pose_id - info.answered_frame_id <= kPoseLag);
  const std::string seen =
      std::to_string(info.width) + "x" + std::to_string(info.height);
  bridge::ReleasePicture(channel);
  // The first frames may precede the window's first paint.
  const bool is_wrong = !is_painted && !results.latencies.empty();
  if (is_wrong) {
    return Fail("wrong picture, " + seen);
  }

  return is_answering ||
         Fail("answered pose " + std::to_string(info.answered_frame_id) +
              " at " + std::to_string(pose_id));
}

bool Report(Results& results) {
  results.latencies.erase(results.latencies.begin(),
                          results.latencies.begin() + kWarmupFrames);
  LARGE_INTEGER frequency{};
  QueryPerformanceFrequency(&frequency);
  const double seconds =
      static_cast<double>(results.last_ticks - results.first_ticks) /
      static_cast<double>(frequency.QuadPart);
  const double rate = (kFrames - 1) / seconds;
  std::vector<double>& latencies = results.latencies;
  std::sort(latencies.begin(), latencies.end());
  const double median = latencies[latencies.size() / 2];
  std::printf(
      "2560x1440 -> 1920x1080: %.1f fps; paint to read latency median "
      "%.1f ms, p99 %.1f ms\n",
      rate, median, latencies[latencies.size() * kPercent99 / 100]);
  const bool is_fast_enough =
      rate >= kMinFramesPerSecond && median <= kMaxMedianLatencyMs;
  return is_fast_enough || Fail("too slow");
}

bool Measure(const bridge::SharedRegion& region) {
  Results results;
  const ULONGLONG deadline = GetTickCount64() + (ULONGLONG{3} * kTimeoutMs);
  constexpr std::size_t kTotal = kFrames + kWarmupFrames;
  for (std::size_t i_count = 0; i_count < kTotal;
       i_count = results.latencies.size()) {
    const bool is_waited = GetTickCount64() <= deadline &&
                           region.Wait(bridge::Side::kPeer, kFrameTimeoutMs);
    if (!is_waited) {
      return Fail("frames stopped after " +
                  std::to_string(results.latencies.size()));
    }

    if (!ReadOne(region, results)) {
      return false;
    }
  }

  return Report(results);
}

// Once the plugin shows no host frame, pictures must answer none.
bool AnswersNothing(const bridge::SharedRegion& region) {
  Report(region, 0);
  bridge::Channel& channel = region.ChannelOf(bridge::Side::kPeer);
  const ULONGLONG deadline = GetTickCount64() + kTimeoutMs;
  bool is_cleared = false;
  bool is_waiting = true;
  while (is_waiting) {
    const bool is_in_time = GetTickCount64() <= deadline;
    const bool is_signalled =
        is_in_time && region.Wait(bridge::Side::kPeer, kKeepAliveMs);
    if (!is_signalled) {
      break;
    }

    const std::optional<std::uint32_t> slot = bridge::AcquirePicture(channel);
    is_cleared = slot && channel.pictures[*slot].answered_frame_id == 0;
    bridge::ReleasePicture(channel);
    is_waiting = !is_cleared;
  }

  return is_cleared || Fail("still answering a pose while showing none");
}

// With the target frozen, pictures must keep coming.
bool StaysAlive(const bridge::SharedRegion& region, HANDLE thread) {
  SuspendThread(thread);
  bool is_alive = true;
  for (int i = 0; i < kStillPictures && is_alive; ++i) {
    is_alive = region.Wait(bridge::Side::kPeer, kKeepAliveMs);
  }

  return is_alive || Fail("no picture of an unchanged window");
}

bool Run(const std::wstring& helper) {
  const bridge::UniqueHandle job(CreateJobObjectW(nullptr, nullptr));
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
  limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits,
                          sizeof(limits));

  const std::wstring name =
      L"Local\\capture_test_" + std::to_wstring(GetCurrentProcessId());
  bridge::SharedRegion region;
  std::string error;
  if (!region.Open(name, error)) {
    return Fail(error);
  }

  wchar_t self[MAX_PATH] = {};
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  const std::wstring quoted = L"\"" + helper + L"\"";
  const Child missing =
      Start(job.get(),
            quoted + L" --exe no_such_program.exe --wait 0 --name " + name);
  const bool is_refused =
      missing.process && ExitsWith(missing.process, false, "missing target");
  if (!is_refused) {
    return false;
  }

  const Child target =
      Start(job.get(), L"\"" + std::wstring(self) + L"\" target");
  if (!target.process) {
    return false;
  }

  const Child capture =
      Start(job.get(), quoted + L" --pid " + std::to_wstring(target.id) +
                           L" --name " + name);
  const bool is_relayed = capture.process && Measure(region) &&
                          AnswersNothing(region) &&
                          StaysAlive(region, target.thread.get());
  if (!is_relayed) {
    return false;
  }

  TerminateProcess(target.process.get(), 0);
  return ExitsWith(capture.process, true, "after the target exited");
}

}  // namespace
}  // namespace capture_test

int wmain(int argument_count, wchar_t* const* arguments) {
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  const bool has_argument = argument_count == 2;
  if (!has_argument) {
    std::printf("usage: capture_test <multiverse_capture.exe>\n");
    return 1;
  }

  const std::wstring argument = arguments[1];
  const bool is_target = argument == L"target";
  if (is_target) {
    return capture_test::RunTargetWindow();
  }

  const bool is_passed =
      capture_test::ToneMapsToSdr() && capture_test::Run(argument);
  std::printf("%s\n", is_passed ? "PASSED" : "FAILED");
  return is_passed ? 0 : 1;
}
