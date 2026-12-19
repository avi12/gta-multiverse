#include "core/log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <memory>
#include <mutex>

namespace multiverse::core {
namespace {

std::mutex& LogMutex() {
  static std::mutex mutex;
  return mutex;
}

using File = std::unique_ptr<std::FILE, decltype(&std::fclose)>;

File& LogFile() {
  static File file(nullptr, &std::fclose);
  return file;
}

}  // namespace

void InitLog(const std::filesystem::path& path) {
  const std::scoped_lock lock(LogMutex());
  LogFile().reset(_wfopen(path.c_str(), L"w"));
}

void Log(const char* format, ...) {
  const std::scoped_lock lock(LogMutex());
  std::FILE* file = LogFile().get();
  if (!file) {
    return;
  }
  SYSTEMTIME now;
  GetLocalTime(&now);
  std::fprintf(file, "[%02u:%02u:%02u.%03u] ", now.wHour, now.wMinute,
               now.wSecond, now.wMilliseconds);
  va_list args = nullptr;
  va_start(args, format);
  std::vfprintf(file, format, args);
  va_end(args);
  std::fputc('\n', file);
  std::fflush(file);
}

}  // namespace multiverse::core
