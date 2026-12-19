// Unattended test runs, switched on by the MULTIVERSE_TEST environment variable:
// the window stays off-screen, sound is muted, the mouse is left alone and a new
// game starts by itself.
#ifndef TOOLS_CLASSICS_PLUGIN_TEST_MODE_H_
#define TOOLS_CLASSICS_PLUGIN_TEST_MODE_H_

namespace classics {

bool IsTestRun();

// Call on the game's main thread, before it creates its window.
void PrepareTestRun();

// Drives the run for as long as the process lives. Never returns.
void DriveTestRun();

}  // namespace classics

#endif  // TOOLS_CLASSICS_PLUGIN_TEST_MODE_H_
