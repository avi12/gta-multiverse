// multiverse_gta5_gameplay.dll: what the GTA V plugin does each frame. It logs
// where the player stands, and while the host publishes poses on the frame
// bridge it drives a scripted camera from them. When the host's player walks
// through its doorway, the GTA V player takes over until they walk back.

#include <windows.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "bridge/channel.h"
#include "bridge/protocol.h"
#include "bridge/stamp/frame_stamp.h"
#include "core/files/log.h"
#include "core/windows/foreground.h"
#include "main.h"
#include "natives.h"
#include "plugins/gta5/camera_math.h"
#include "plugins/gta5/gameplay_api.h"
#include "plugins/gta5/pose_feed.h"
#include "plugins/gta5/scenery/scenery_scan.h"
#include "plugins/gta5/scripted_camera.h"
#include "plugins/gta5/visit/visit.h"

namespace {

constexpr ULONGLONG kReportMilliseconds = 5000;

void LogPlayer() {
  const Ped ped = PLAYER::PLAYER_PED_ID();
  const Vector3 at = ENTITY::GET_ENTITY_COORDS(ped, TRUE);
  multiverse::core::Log("gta5: player at %.2f %.2f %.2f", at.x, at.y, at.z);
}

// Paints which host frame this picture shows, for whoever publishes it.
void DrawStamp(std::uint64_t frame_id) {
  constexpr int kWhite = 255;
  for (int i_cell = 0; i_cell < bridge::kStampCells; ++i_cell) {
    const int shade = bridge::IsStampCellLit(frame_id, i_cell) ? kWhite : 0;
    // Placed by its centre, in parts of the screen.
    GRAPHICS::DRAW_RECT(
        bridge::kStampCellWidth * (static_cast<float>(i_cell) + 0.5F),
        1.0F - (bridge::kStampCellHeight / 2.0F), bridge::kStampCellWidth,
        bridge::kStampCellHeight, shade, shade, shade, kWhite);
  }
}

// Everything that lasts from frame to frame.
struct Session {
  multiverse::gta5::PoseFeed feed;
  multiverse::gta5::ScriptedCamera camera;
  multiverse::gta5::Visit visit;
  multiverse::gta5::SceneryScan scenery;
  bridge::CrossingWatch entries{0};
  std::uint32_t returns = 0;
  ULONGLONG reported_ms = 0;
};

void Frame(Session& session, bool is_enabled) {
  auto& [feed, camera, visit, scenery, entries, returns, reported_ms] = session;
  const ULONGLONG now_ms = GetTickCount64();
  const bool is_report_due = now_ms - reported_ms >= kReportMilliseconds;
  if (is_report_due) {
    LogPlayer();
    reported_ms = now_ms;
  }

  const std::optional<bridge::Pose> pose = feed.Poll(now_ms);
  const std::optional<bridge::Pose> latest = feed.Latest();
  const bool has_entered = latest && entries.Take(latest->crossings);
  const bool is_arriving = has_entered && is_enabled;
  if (is_arriving) {
    camera.Release();
    feed.Report(returns);
    visit.Arrive(latest->player_heading);
  }

  const bool is_driving = pose && is_enabled && !visit.IsActive();
  const std::optional<multiverse::gta5::CameraShot> shot =
      is_driving ? multiverse::gta5::ShotOf(*pose) : std::nullopt;
  if (shot) {
    camera.Drive(*shot);
    DrawStamp(pose->frame_id);
    scenery.Step();
  } else {
    camera.Release();
  }

  const bool has_walked_back =
      visit.IsActive() && visit.Update(feed.HostProcess());
  if (has_walked_back) {
    ++returns;
  }

  feed.Report(returns);
  // After the report that says so is out.
  if (has_walked_back) {
    multiverse::core::BringProcessToFront(feed.HostProcess());
  }
}

}  // namespace

void* MultiverseGta5Start(const wchar_t* log) {
  multiverse::core::AppendLog(log);
  auto session = std::make_unique<Session>();
  std::string error;
  const bool is_bridged = session->feed.Open(error);
  if (!is_bridged) {
    multiverse::core::Log("gta5: no bridge: %s", error.c_str());
  }
  const std::optional<bridge::Pose> leftover = session->feed.Latest();
  session->entries = bridge::CrossingWatch(leftover ? leftover->crossings : 0);
  return session.release();
}

void MultiverseGta5Frame(void* session, bool is_enabled) {
  Frame(*static_cast<Session*>(session), is_enabled);
}

void MultiverseGta5Stop(void* session) {
  const std::unique_ptr<Session> owned(static_cast<Session*>(session));
  owned->camera.Release();
}
