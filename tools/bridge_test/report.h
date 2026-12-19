// Timing samples, failure messages and the test's shared settings.
#ifndef BRIDGE_TEST_REPORT_H_
#define BRIDGE_TEST_REPORT_H_

#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

#include "bridge/protocol.h"
#include "bridge/shared_region.h"

namespace bridge_test {

inline constexpr std::uint32_t kWidth = bridge::kMaxWidth;
inline constexpr std::uint32_t kHeight = bridge::kMaxHeight;
inline constexpr std::uint32_t kPitch = bridge::kMaxPitch;
// Lockstep frames, the first few of which are not timed.
inline constexpr std::uint64_t kFrames = 320;
inline constexpr std::uint64_t kWarmupFrames = 20;
inline constexpr DWORD kTimeoutMs = 10'000;

std::uint64_t Ticks();
double MillisecondsSince(std::uint64_t start_ticks);

// Prints what failed and returns false.
bool Fail(const std::string& what);
// Fails with the HRESULT unless it succeeded.
bool Check(HRESULT result, const char* what);

class Samples {
 public:
  void Add(double milliseconds) {
    values_.push_back(milliseconds);
  }
  // Mean, median and 99th percentile on one line.
  void Print(const char* name) const;

 private:
  std::vector<double> values_;
};

// The pose both sides can verify from its frame number alone.
bridge::Pose MakePose(std::uint64_t frame_id);
bool IsPoseOf(const bridge::Pose& pose, std::uint64_t frame_id);

// Publishes a filled slot of `writer`'s channel as a full-size picture.
void Publish(const bridge::SharedRegion& region, bridge::Side writer,
             std::uint32_t slot, const bridge::PictureInfo& frame);

}  // namespace bridge_test

#endif  // BRIDGE_TEST_REPORT_H_
