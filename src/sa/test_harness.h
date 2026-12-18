// Test-only (MULTIVERSE_TEST_HARNESS builds): lets automated launches run
// unseen and unheard. Mutes the game and saves the rendered frame as a BMP
// every few seconds, so a run can be checked without looking at a screen.
// Also logs which ASI plugins are loaded.

#ifndef GTA_MULTIVERSE_SRC_SA_TEST_HARNESS_H_
#define GTA_MULTIVERSE_SRC_SA_TEST_HARNESS_H_

#include <filesystem>

namespace multiverse::sa {

struct TestHarnessOptions {
  std::filesystem::path capture_folder;
  int capture_interval_seconds = 8;
  int capture_count = 6;
  // Holds the game clock at this hour (0-23) for comparable frames; -1
  // leaves time running.
  int clock_hour = -1;
};

// Must run before WinMain. Returns false if a hook was skipped.
bool InstallTestHarness(const TestHarnessOptions& options);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_TEST_HARNESS_H_
