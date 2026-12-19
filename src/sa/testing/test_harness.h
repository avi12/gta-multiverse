// Test-only (MULTIVERSE_TEST_HARNESS builds): lets automated launches run
// unseen and unheard. Mutes the game and saves the rendered frame as a BMP
// every few seconds, so a run can be checked without looking at a screen.
// Also logs which ASI plugins are loaded.

#ifndef GTA_MULTIVERSE_SRC_SA_TESTING_TEST_HARNESS_H_
#define GTA_MULTIVERSE_SRC_SA_TESTING_TEST_HARNESS_H_

#include <filesystem>
#include <optional>

#include "sa/world/player.h"

namespace multiverse::sa {

inline constexpr int kDefaultCaptureCount = 6;

struct TestHarnessOptions {
  std::filesystem::path capture_folder;
  int capture_interval_seconds = 8;
  int capture_count = kDefaultCaptureCount;
  // Holds the game clock at this hour (0-23) for comparable frames; -1
  // leaves time running.
  int clock_hour = -1;
  // Keeps the player on the ground at this spot (z: highest surface to look
  // for), facing `vantage_heading` degrees (0 north, counter-clockwise), for
  // views such as distant lights over the city; unset leaves the player
  // where the game puts them.
  std::optional<Vector3> vantage;
  float vantage_heading = 0.0f;
  // Opens the pause menu on this page (eMenuPage, e.g. 27 = Display Setup >
  // Advanced) before the first capture; -1 keeps the menu closed.
  int menu_page = -1;
};

// Must run before WinMain. Returns false if a hook was skipped.
bool InstallTestHarness(const TestHarnessOptions& options);

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_TESTING_TEST_HARNESS_H_
