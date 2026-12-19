// The frame bridge's shared-memory layout, one for the x86 host and the x64
// peer. Every size and offset is asserted, so both builds agree or neither
// compiles. Zeroed memory is a valid empty state.
#ifndef BRIDGE_PROTOCOL_H_
#define BRIDGE_PROTOCOL_H_

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace bridge {

inline constexpr std::uint32_t kMagic = 0x42524447;  // "GDRB" in memory.
// Bump on any layout or meaning change; it is also part of the object names.
inline constexpr std::uint32_t kVersion = 1;

inline constexpr std::uint32_t kMaxWidth = 1920;
inline constexpr std::uint32_t kMaxHeight = 1080;
// Pictures are B8G8R8X8: D3DFMT_X8R8G8B8 and DXGI_FORMAT_B8G8R8A8_UNORM.
inline constexpr std::uint32_t kBytesPerPixel = 4;
inline constexpr std::uint32_t kMaxPitch = kMaxWidth * kBytesPerPixel;
inline constexpr std::size_t kSlotBytes =
    std::size_t{kMaxPitch} * std::size_t{kMaxHeight};
// Latest, being read, being written.
inline constexpr std::uint32_t kSlotCount = 3;

// Who writes a channel. Each side reads the other's.
enum class Side : std::uint32_t {
  kHost = 0,
  kPeer = 1
};
inline constexpr std::uint32_t kSideCount = 2;

struct Vector3 {
  float x;
  float y;
  float z;
};

// Where the sender's camera and player are, in the sender's own world units
// and axes. The peer's pose says only what it did with the host's: `frame_id`
// is the host frame its camera shows (0 while it shows none) and `crossings`
// counts the walks back.
struct Pose {
  std::uint64_t frame_id;
  std::uint64_t timestamp_ticks;  // QueryPerformanceCounter.
  Vector3 camera_position;
  Vector3 camera_right;
  Vector3 camera_up;
  Vector3 camera_forward;
  Vector3 player_position;
  float player_heading;  // Radians around z.
  float vertical_fov;    // Radians.
  float near_plane;
  float far_plane;
  std::uint32_t crossings;  // Walks through the doorway into the other side.
};

struct PictureInfo {
  std::uint64_t frame_id;
  // The other side's Pose::frame_id this picture was rendered from, or 0.
  std::uint64_t answered_frame_id;
  std::uint64_t timestamp_ticks;  // When it was published.
  std::uint32_t width;
  std::uint32_t height;
  std::uint32_t pitch;
  std::uint32_t reserved;
};

struct Channel {
  // Seqlock over `pose`: odd while it is written, 0 before the first one.
  std::atomic<std::uint32_t> pose_sequence;
  // Slot numbers plus one, 0 for none.
  std::atomic<std::uint32_t> latest_slot;
  std::atomic<std::uint32_t> reading_slot;
  // Process id of the writer, 0 until it has joined.
  std::atomic<std::uint32_t> writer_process_id;
  Pose pose;
  PictureInfo pictures[kSlotCount];
};

struct Header {
  std::atomic<std::uint32_t> magic;  // Written last by whoever creates.
  std::uint32_t version;
  std::uint32_t header_bytes;
  std::uint32_t region_bytes;
  Channel channels[kSideCount];
};

// Pixels start on a page of their own, after the header.
inline constexpr std::size_t kPixelsOffset = 4096;
inline constexpr std::size_t kRegionBytes =
    kPixelsOffset + (std::size_t{kSideCount} * kSlotCount * kSlotBytes);

// The layout, spelled out so that a change cannot pass unnoticed.
inline constexpr std::size_t kVector3Bytes = 12;
inline constexpr std::size_t kPoseBytes = 96;
inline constexpr std::size_t kPictureInfoBytes = 40;
inline constexpr std::size_t kChannelBytes = 232;
inline constexpr std::size_t kHeaderBytes = 480;
inline constexpr std::size_t kCameraPositionOffset = 16;
inline constexpr std::size_t kHeadingOffset = 76;
inline constexpr std::size_t kWidthOffset = 24;
inline constexpr std::size_t kPoseOffset = 16;
inline constexpr std::size_t kPicturesOffset = 112;
inline constexpr std::size_t kChannelsOffset = 16;

static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
static_assert(sizeof(std::atomic<std::uint32_t>) == sizeof(std::uint32_t));
static_assert(sizeof(Vector3) == kVector3Bytes);
static_assert(sizeof(Pose) == kPoseBytes);
static_assert(offsetof(Pose, camera_position) == kCameraPositionOffset);
static_assert(offsetof(Pose, player_heading) == kHeadingOffset);
static_assert(sizeof(PictureInfo) == kPictureInfoBytes);
static_assert(offsetof(PictureInfo, width) == kWidthOffset);
static_assert(sizeof(Channel) == kChannelBytes);
static_assert(offsetof(Channel, pose) == kPoseOffset);
static_assert(offsetof(Channel, pictures) == kPicturesOffset);
static_assert(sizeof(Header) == kHeaderBytes);
static_assert(offsetof(Header, channels) == kChannelsOffset);
static_assert(sizeof(Header) <= kPixelsOffset);

}  // namespace bridge

#endif  // BRIDGE_PROTOCOL_H_
