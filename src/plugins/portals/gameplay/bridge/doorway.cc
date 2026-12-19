// The poses sent are in San Andreas axes, with positions as offsets from the
// floor of the doorway; the peer maps them into its own world.

#include "plugins/portals/gameplay/bridge/doorway.h"

#include <cmath>
#include <optional>
#include <span>
#include <string>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/region_name.h"
#include "core/files/log.h"
#include "core/keys.h"
#include "plugins/portals/gameplay/bridge/street.h"
#include "portal/portal_renderer.h"

namespace multiverse::portals {
namespace {

constexpr std::uint64_t kProbeMs = 1000;
// A peer that has sent nothing for this long is not publishing.
constexpr std::uint64_t kPictureLifeMs = 2000;
constexpr float kFarPlane = 1000.0f;
constexpr int kModeHotkey = VK_F9;

// Whether the peer's process has ended. One yet to join has not.
bool HasPeerExited(const bridge::SharedRegion& region) {
  const DWORD id =
      region.ChannelOf(bridge::Side::kPeer).writer_process_id.load();
  const bool has_joined = id != 0;
  if (!has_joined) {
    return false;
  }
  const bridge::UniqueHandle process(OpenProcess(SYNCHRONIZE, FALSE, id));
  if (!process) {
    return GetLastError() == ERROR_INVALID_PARAMETER;  // No such process.
  }
  return WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0;
}

// The peer's count of walks back.
std::uint32_t ReturnsOf(const bridge::SharedRegion& region) {
  const std::optional<bridge::Pose> pose =
      bridge::ReadPose(region.ChannelOf(bridge::Side::kPeer));
  return pose ? pose->crossings : 0;
}

bridge::Vector3 ToBridge(const core::Vector3& vector) {
  return {vector.x, vector.y, vector.z};
}

}  // namespace

bool BridgeDoorway::Connect() {
  const std::uint64_t now = GetTickCount64();
  const bool is_due = now - last_probe_ >= kProbeMs;
  if (!is_due) {
    return region_ != nullptr;
  }
  last_probe_ = now;
  if (region_) {
    if (HasPeerExited(*region_)) {
      core::Log("bridge: the peer has gone");
      ReleaseDevice();
      region_.reset();
      is_away_ = false;
    }
    return region_ != nullptr;
  }
  if (!bridge::SharedRegion::Exists(bridge::kRegionName)) {
    return false;
  }
  auto region = std::make_unique<bridge::SharedRegion>();
  std::string error;
  if (!region->Open(bridge::kRegionName, error)) {
    if (!has_logged_failure_) {
      core::Log("bridge: %s", error.c_str());
      has_logged_failure_ = true;
    }
    return false;
  }
  // A region left by a dead peer, held open by someone else.
  if (HasPeerExited(*region)) {
    return false;
  }
  region->ChannelOf(bridge::Side::kHost)
      .writer_process_id.store(GetCurrentProcessId());
  region_ = std::move(region);
  // Unlike a count from 1, never taken for a request of an earlier DLL.
  LARGE_INTEGER ticks = {};
  QueryPerformanceCounter(&ticks);
  frame_id_ = static_cast<std::uint64_t>(ticks.QuadPart);
  core::Log("bridge: a peer is there");
  return true;
}

void BridgeDoorway::SendPose(const core::View& view,
                             const core::Vector3& player, float heading) {
  // Counted first: in `a[++id] = {id}` the right side is read before the count.
  ++frame_id_;
  requests_[frame_id_ % kRequestCount] = {frame_id_, view};
  LARGE_INTEGER ticks = {};
  QueryPerformanceCounter(&ticks);
  const portal::Portal here = {.host = door_};
  const bridge::Pose pose = {
      .frame_id = frame_id_,
      .timestamp_ticks = static_cast<std::uint64_t>(ticks.QuadPart),
      .camera_position = ToBridge(core::Subtract(view.position, door_.floor)),
      .camera_right = ToBridge(core::Cross(view.forward, view.up)),
      .camera_up = ToBridge(view.up),
      .camera_forward = ToBridge(view.forward),
      .player_position = ToBridge(core::Subtract(player, door_.floor)),
      .player_heading = heading,
      .vertical_fov = 2.0f * std::atan(view.tan_half_vertical_fov),
      .near_plane = portal::GuestCamera(here, view).near_clip,
      .far_plane = kFarPlane,
      .crossings = crossings_};
  bridge::WritePose(region_->ChannelOf(bridge::Side::kHost), pose);
  region_->Signal(bridge::Side::kHost);
}

bool BridgeDoorway::Upload(IDirect3DDevice9* device, std::uint32_t slot) {
  // Copied once, then checked: the peer may write anything, at any time.
  const bridge::PictureInfo info =
      region_->ChannelOf(bridge::Side::kPeer).pictures[slot];
  const bool is_new = info.frame_id != picture_id_;
  const Request& request = requests_[info.answered_frame_id % kRequestCount];
  const bool is_answer =
      info.answered_frame_id != 0 && request.frame_id == info.answered_frame_id;
  const bool is_sound = info.width != 0 && info.width <= bridge::kMaxWidth &&
                        info.height != 0 && info.height <= bridge::kMaxHeight &&
                        info.pitch == info.width * bridge::kBytesPerPixel;
  const bool is_wanted = is_new && is_answer && is_sound;
  if (!is_wanted) {
    return false;
  }
  const bool is_resized =
      !transfer_ || info.width != width_ || info.height != height_;
  if (is_resized) {
    auto transfer = std::make_unique<bridge::D3d9Transfer>();
    const HRESULT created = transfer->Create(device, info.width, info.height);
    if (FAILED(created)) {
      core::Log("bridge: no %ux%u texture, %08lx", info.width, info.height,
                created);
      return false;
    }
    transfer_ = std::move(transfer);
    width_ = info.width;
    height_ = info.height;
    picture_time_ = 0;  // The new texture holds nothing yet.
  }
  if (FAILED(transfer_->Upload(region_->Pixels(bridge::Side::kPeer, slot)))) {
    core::Log("bridge: cannot upload a picture");
    return false;
  }
  const bool is_first = picture_time_ == 0;
  if (is_first) {
    core::Log("bridge: %ux%u pictures, doorway at %.1f %.1f %.1f", info.width,
              info.height, door_.floor.x, door_.floor.y, door_.floor.z);
  }
  picture_id_ = info.frame_id;
  picture_view_ = request.view;
  return true;
}

void BridgeDoorway::TakePicture(IDirect3DDevice9* device) {
  bridge::Channel& incoming = region_->ChannelOf(bridge::Side::kPeer);
  const std::optional<std::uint32_t> slot = bridge::AcquirePicture(incoming);
  if (!slot) {
    return;
  }
  if (Upload(device, *slot)) {
    picture_time_ = GetTickCount64();
  }
  bridge::ReleasePicture(incoming);
}

void BridgeDoorway::CycleModeOnHotkey() {
  DWORD front = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &front);
  const bool is_focused = front == GetCurrentProcessId();
  const bool is_down =
      is_focused && core::IsKeyHeld(GetAsyncKeyState(kModeHotkey));
  const bool is_new_press = is_down && !is_mode_key_held_;
  is_mode_key_held_ = is_down;
  if (!is_new_press) {
    return;
  }
  const int next =
      (static_cast<int>(mode_) + 1) % static_cast<int>(Mode::kCount);
  mode_ = static_cast<Mode>(next);
  core::Log("bridge: doorway mode %d", next);
}

void BridgeDoorway::TakeScenery() {
  if (!scenery_mapping_.Open(false)) {
    return;
  }
  const bridge::SceneryLayout& layout = scenery_mapping_.Layout();
  const std::uint32_t scans = layout.scans.load(std::memory_order_acquire);
  const bool has_moved = scenery_floor_.x != door_.floor.x ||
                         scenery_floor_.y != door_.floor.y ||
                         scenery_floor_.z != door_.floor.z;
  const bool is_new = scans != 0 && (scans != scans_ || has_moved);
  if (!is_new) {
    return;
  }
  if (scenery_.empty()) {
    core::Log("bridge: the peer's street has arrived");
  }
  scans_ = scans;
  scenery_floor_ = door_.floor;
  PlaceStreet(layout.points[scans % bridge::kScenerySlots], door_.floor,
              scenery_);
}

void BridgeDoorway::Update(IDirect3DDevice9* device, const portal::Anchor& door,
                           const core::View& view, const core::Vector3& player,
                           float heading) {
  if (!region_) {
    return;
  }
  door_ = door;
  view_ = view;
  SendPose(view, player, heading);
  CycleModeOnHotkey();
  const bool is_held_still = mode_ == Mode::kStill && picture_time_ != 0;
  if (is_held_still) {
    picture_time_ = GetTickCount64();  // Still alive, just not replaced.
  } else {
    TakePicture(device);
  }
  TakeScenery();
  const bool is_publishing =
      picture_time_ != 0 && GetTickCount64() - picture_time_ < kPictureLifeMs;
  is_shown_ = is_publishing;
}

bool BridgeDoorway::Enter(const core::Vector3& from, const core::Vector3& to) {
  // Not `is_shown_`: this is asked before the frame's update has set it.
  const bool has_picture =
      picture_time_ != 0 && GetTickCount64() - picture_time_ < kPictureLifeMs;
  const bool has_walked_through =
      region_ && has_picture &&
      portal::Crossed(door_, portal::kDoorwayWidth, from, to);
  if (has_walked_through) {
    ++crossings_;
    returns_ = bridge::CrossingWatch(ReturnsOf(*region_));
    is_away_ = true;
    core::Log("bridge: the player walked through");
  }
  return has_walked_through;
}

bool BridgeDoorway::HasComeBack() {
  const bool has_returned =
      is_away_ && region_ && returns_.Take(ReturnsOf(*region_));
  if (has_returned) {
    is_away_ = false;
  }
  return has_returned;
}

void BridgeDoorway::Draw(IDirect3DDevice9* device,
                         const core::Vector3& eye) const {
  const portal::Portal here = {.host = door_};
  const bool is_drawn =
      is_shown_ && transfer_ && portal::IsInFront(here, view_);
  if (is_drawn) {
    const std::span<const core::Vector3> shape =
        mode_ == Mode::kFlat ? std::span<const core::Vector3>() : scenery_;
    portal::DrawPortal(
        device, here,
        {transfer_->Texture(), picture_view_, shape, bridge::kSceneryColumns},
        eye);
  }
}

void BridgeDoorway::ReleaseDevice() {
  transfer_.reset();
  picture_id_ = 0;
  picture_time_ = 0;
  is_shown_ = false;
}

}  // namespace multiverse::portals
