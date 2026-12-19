// Creating, checking and mapping the shared region.
#include "bridge/shared_region.h"

#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

#include "bridge/protocol.h"

namespace bridge {
namespace {

// How long an opener waits for the creator to finish the header.
constexpr int kHeaderAttempts = 200;
constexpr DWORD kHeaderRetryMs = 5;

std::string LastError(const char* call) {
  return std::string(call) + " failed: " + std::to_string(GetLastError());
}

std::uint32_t IndexOf(Side side) {
  return static_cast<std::uint32_t>(side);
}

std::wstring VersionedName(const std::wstring& name) {
  return name + L"_v" + std::to_wstring(kVersion);
}

}  // namespace

bool SharedRegion::Exists(const std::wstring& name) {
  const UniqueHandle mapping(
      OpenFileMappingW(FILE_MAP_READ, FALSE, VersionedName(name).c_str()));
  return mapping != nullptr;
}

bool SharedRegion::Open(const std::wstring& name, std::string& error) {
  const std::wstring base = VersionedName(name);
  mapping_.reset(
      CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
                         static_cast<DWORD>(kRegionBytes), base.c_str()));
  const bool is_creator = GetLastError() != ERROR_ALREADY_EXISTS;
  if (!mapping_) {
    error = LastError("CreateFileMappingW");
    return false;
  }

  view_.reset(
      MapViewOfFile(mapping_.get(), FILE_MAP_ALL_ACCESS, 0, 0, kRegionBytes));
  if (!view_) {
    error = LastError("MapViewOfFile");
    return false;
  }

  Header& header = GetHeader();
  if (is_creator) {
    header.version = kVersion;
    header.header_bytes = sizeof(Header);
    header.region_bytes = static_cast<std::uint32_t>(kRegionBytes);
    header.magic.store(kMagic, std::memory_order_release);
  }

  for (int i_attempt = 0; i_attempt < kHeaderAttempts; ++i_attempt) {
    const bool is_ready =
        header.magic.load(std::memory_order_acquire) == kMagic;
    if (is_ready) {
      break;
    }

    Sleep(kHeaderRetryMs);
  }

  const bool is_compatible =
      header.magic.load(std::memory_order_acquire) == kMagic &&
      header.version == kVersion && header.header_bytes == sizeof(Header) &&
      header.region_bytes == kRegionBytes;
  if (!is_compatible) {
    error = "the shared region has another version or layout";
    return false;
  }

  for (std::uint32_t i_side = 0; i_side < kSideCount; ++i_side) {
    const std::wstring event_name = base + L"_frame" + std::to_wstring(i_side);
    events_[i_side].reset(
        CreateEventW(nullptr, FALSE, FALSE, event_name.c_str()));
    if (!events_[i_side]) {
      error = LastError("CreateEventW");
      return false;
    }
  }

  return true;
}

Header& SharedRegion::GetHeader() const {
  return *static_cast<Header*>(view_.get());
}

Channel& SharedRegion::ChannelOf(Side writer) const {
  return GetHeader().channels[IndexOf(writer)];
}

std::byte* SharedRegion::Pixels(Side writer, std::uint32_t slot) const {
  const std::size_t index = (std::size_t{IndexOf(writer)} * kSlotCount) + slot;
  return static_cast<std::byte*>(view_.get()) + kPixelsOffset +
         (index * kSlotBytes);
}

void SharedRegion::Signal(Side writer) const {
  SetEvent(events_[IndexOf(writer)].get());
}

bool SharedRegion::Wait(Side writer, DWORD timeout_ms) const {
  return WaitForSingleObject(events_[IndexOf(writer)].get(), timeout_ms) ==
         WAIT_OBJECT_0;
}

}  // namespace bridge
