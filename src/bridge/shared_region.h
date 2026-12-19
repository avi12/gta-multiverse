// The named file mapping and events both processes open. Either may start
// first.
#ifndef BRIDGE_SHARED_REGION_H_
#define BRIDGE_SHARED_REGION_H_

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <type_traits>

#include "bridge/protocol.h"

namespace bridge {

struct HandleCloser {
  void operator()(HANDLE handle) const {
    CloseHandle(handle);
  }
};
using UniqueHandle =
    std::unique_ptr<std::remove_pointer_t<HANDLE>, HandleCloser>;

struct ViewUnmapper {
  void operator()(void* view) const {
    UnmapViewOfFile(view);
  }
};

class SharedRegion {
 public:
  // Whether either side has created `name`'s region, without mapping it.
  static bool Exists(const std::wstring& name);

  // False, with the reason in `error`, if the objects cannot be opened or
  // were laid out by another version.
  bool Open(const std::wstring& name, std::string& error);

  [[nodiscard]] Channel& ChannelOf(Side writer) const;
  [[nodiscard]] std::byte* Pixels(Side writer, std::uint32_t slot) const;

  // Wakes the reader of `writer`'s channel after a publish.
  void Signal(Side writer) const;
  // False on timeout.
  [[nodiscard]] bool Wait(Side writer, DWORD timeout_ms) const;

 private:
  [[nodiscard]] Header& GetHeader() const;

  UniqueHandle mapping_;
  std::unique_ptr<void, ViewUnmapper> view_;
  UniqueHandle events_[kSideCount];
};

}  // namespace bridge

#endif  // BRIDGE_SHARED_REGION_H_
