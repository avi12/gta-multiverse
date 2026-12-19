#include "core/log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace multiverse::core {
namespace {

std::mutex& LogMutex() {
  static std::mutex mutex;
  return mutex;
}

std::FILE*& LogFile() {
  static std::FILE* file = nullptr;
  return file;
}

}  // namespace

void InitLog(const std::filesystem::path& path) {
  std::scoped_lock lock(LogMutex());
  if (LogFile() != nullptr) {
    std::fclose(LogFile());
  }
  LogFile() = _wfopen(path.c_str(), L"w");
}

void Log(const char* format, ...) {
  std::scoped_lock lock(LogMutex());
  std::FILE* file = LogFile();
  if (file == nullptr) {
    return;
  }
  SYSTEMTIME now;
  GetLocalTime(&now);
  std::fprintf(file, "[%02u:%02u:%02u.%03u] ", now.wHour, now.wMinute,
               now.wSecond, now.wMilliseconds);
  va_list args;
  va_start(args, format);
  std::vfprintf(file, format, args);
  va_end(args);
  std::fputc('\n', file);
  std::fflush(file);
}

}  // namespace multiverse::core
