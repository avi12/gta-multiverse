// Test-only: traces crashes of unattended runs in the plugin log.

#ifndef GTA_MULTIVERSE_SRC_SA_TESTING_EXCEPTION_LOG_H_
#define GTA_MULTIVERSE_SRC_SA_TESTING_EXCEPTION_LOG_H_

namespace multiverse::sa {

// Logs the first access violations and C++ exceptions from now on.
void LogExceptions();

}  // namespace multiverse::sa

#endif  // GTA_MULTIVERSE_SRC_SA_TESTING_EXCEPTION_LOG_H_
