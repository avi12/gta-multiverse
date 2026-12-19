// The note a gameplay DLL leaves for its successor. It lives on the process
// heap, under a property of the game window, so the host plugin need not know
// about it and it can change without a game restart.

#include "plugins/portals/gameplay/swap/handover.h"

#include <array>
#include <cstdint>
#include <cstring>

#include "core/files/log.h"
#include "core/geometry.h"
#include "engine_api/engine_api.h"

namespace multiverse::portals {
namespace {

constexpr wchar_t kProperty[] = L"multiverse.handover";
// Bump on any change to Handover or GuestWorld::Live.
constexpr std::uint32_t kHandoverVersion = 2;
constexpr std::size_t kGuests = kMaxPlaces - 1;

struct Note {
  portal::GuestWorld::Live live;
  std::uint32_t engine_version;
  std::uint64_t engine_time;
};

struct Handover {
  std::uint32_t version;
  std::size_t size;
  std::size_t inside;
  portal::Vector3 last_position;
  float unused;  // Keeps the layout the previous DLL wrote.
  std::array<Note, kGuests> notes;
};

// Version 1, from before guests held a third picture. A running game may still
// leave one: its guests are taken up so that they can be shut down.
struct OldLive {
  portal::GuestWorld::Exports exports;
  HMODULE module;
  IDirect3DDevice9* device;
  IDirect3DTexture9* target;
  IDirect3DSurface9* depth;
  std::array<IDirect3DTexture9*, 2> pictures;
  IDirect3DStateBlock9* host_state;
  UINT width;
  UINT height;
  bool is_running;
};

struct OldNote {
  OldLive live;
  std::uint32_t engine_version;
  std::uint64_t engine_time;
};

struct OldHandover {
  std::uint32_t version;
  std::size_t size;
  std::size_t inside;
  portal::Vector3 last_position;
  float unused;
  std::array<OldNote, kGuests> notes;
};

Handover FromOld(const OldHandover& old) {
  Handover handover = {.version = kHandoverVersion,
                       .size = sizeof(Handover),
                       .inside = old.inside,
                       .last_position = old.last_position};
  for (std::size_t i = 0; i < kGuests; ++i) {
    const OldLive& live = old.notes.at(i).live;
    handover.notes.at(i) = {{live.exports,
                             live.module,
                             live.device,
                             live.target,
                             live.depth,
                             {live.pictures.at(0), live.pictures.at(1)},
                             live.host_state,
                             live.width,
                             live.height,
                             live.is_running},
                            old.notes.at(i).engine_version,
                            old.notes.at(i).engine_time};
  }
  return handover;
}

// Reads and frees the block a DLL left; all zero if it is not one known.
Handover Read(void* block) {
  Handover handover = {};
  const std::size_t size = HeapSize(GetProcessHeap(), 0, block);
  const bool is_current = size == sizeof(Handover);
  const bool is_old = size == sizeof(OldHandover);
  if (is_current) {
    std::memcpy(&handover, block, sizeof(Handover));
  } else if (is_old) {
    OldHandover old = {};
    std::memcpy(&old, block, sizeof(OldHandover));
    const bool is_first_version = old.version == 1;
    if (is_first_version) {
      handover = FromOld(old);
    }
  }
  HeapFree(GetProcessHeap(), 0, block);
  return handover;
}

}  // namespace

void HandOver(Session& session, HWND window) {
  void* const block = HeapAlloc(GetProcessHeap(), 0, sizeof(Handover));
  if (!block) {
    return;
  }
  Handover handover = {.version = kHandoverVersion,
                       .size = sizeof(Handover),
                       .inside = session.inside,
                       .last_position = session.last_position};
  for (std::size_t i = 0; i < session.worlds.size(); ++i) {
    World& world = *session.worlds[i];
    handover.notes.at(i) = {world.guest.Detach(), multiverse::kEngineApiVersion,
                            world.engine_time};
  }
  std::memcpy(block, &handover, sizeof(Handover));
  SetPropW(window, kProperty, block);
}

void TakeOver(Session& session, HWND window) {
  void* const block = RemovePropW(window, kProperty);
  if (!block) {
    return;
  }
  const Handover handover = Read(block);
  const bool is_readable =
      handover.version == kHandoverVersion && handover.size == sizeof(Handover);
  if (!is_readable) {
    core::Log("swap: unreadable handover; the old guests are left behind");
    return;
  }
  session.inside = handover.inside;
  session.last_position = handover.last_position;
  session.has_booted = true;
  for (std::size_t i = 0; i < session.worlds.size(); ++i) {
    World& world = *session.worlds[i];
    const Note& note = handover.notes.at(i);
    world.guest.Adopt(note.live);
    world.engine_time = note.engine_time;
    const bool is_outdated =
        note.engine_version != multiverse::kEngineApiVersion;
    if (is_outdated) {
      world.guest.Stop();
      world.engine_time = 0;  // Restarts it from the engine now on disk.
    }
  }
}

static_assert(kKeptRows == kMaxPlaces);

void KeepRows(const Session& session, KeptRows& kept) {
  for (std::size_t i = 0; i < kKeptRows; ++i) {
    const Hub& hub = session.hubs[i];
    const portal::Anchor& centre = hub.centre;
    KeptRows::Row& row = kept.rows[i];
    core::Store(centre.floor, row.floor);
    row.heading = centre.heading;
    row.is_placed = hub.is_placed;
  }
}

void RestoreRows(Session& session, const KeptRows& kept) {
  for (std::size_t i = 0; i < kKeptRows; ++i) {
    const KeptRows::Row& row = kept.rows[i];
    session.hubs[i].centre = {core::Load(row.floor), row.heading};
    session.hubs[i].is_placed = row.is_placed;
  }
}

}  // namespace multiverse::portals
