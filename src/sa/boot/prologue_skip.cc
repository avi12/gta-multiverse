// Skips the bodies of the opening missions by rewriting their script.

#include "sa/boot/prologue_skip.h"

#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>

#include "core/files/log.h"
#include "core/memory/memory.h"
#include "core/memory/patch.h"
#include "sa/addresses.h"
#include "sa/hooks/frame_events.h"
#include "sa/script/running_script.h"
#include "sa/script/script_space.h"
#include "sa/world/player.h"

namespace multiverse::sa {
namespace {

using namespace std::string_view_literals;

// Bytes expected at `offset` from the start of a mission, which is where the
// engine loads it. Offsets come from the stock main.scm (scm).
struct ScmMatch {
  std::size_t offset;
  std::string_view bytes;
};

// Every stock mission opens with `name_thread`, then
// `gosub <body>` at kGosubBodyOffset, which returns to kAfterBodyOffset
// (`if wasted_or_busted gosub <failed>`, `gosub <cleanup>`, `end_thread`).
constexpr std::size_t kGosubBodyOffset = 0x0B;
constexpr std::size_t kAfterBodyOffset = 0x12;

// INTRO: the prologue cutscenes (PROLOG1, PROLOG3). Its cleanup starts the
// story threads, including the one that launches INTRO1 from a marker.
constexpr ScmMatch kIntroSignature[] = {
    {0, "\xA4\x03\x09INTRO\0\0\0"sv},
    {kGosubBodyOffset, "\x50\x00\x01\xD1\xFF\xFF\xFF"sv},
};

// INTRO1: "In the Beginning". Its mission-passed routine
// (`$INTRO_PROGRESS += 1`, `set_latest_mission_passed 'INTRO_1'`, ...,
// `return`) sits at kIntro1PassedOffset.
constexpr std::size_t kIntro1PassedOffset = 0x470C;
constexpr ScmMatch kIntro1Signature[] = {
    {0, "\xA4\x03\x09INTRO1\0\0"sv},
    {kGosubBodyOffset, "\x50\x00\x01\x6E\xFC\xFF\xFF"sv},
    {kIntro1PassedOffset, "\x08\x00\x02\x00\x07\x04\x01\x18\x03\x09"sv},
};

// Global variables of the stock main.scm, as byte offsets into ScriptSpace:
// the centre of the marker whose sphere launches INTRO1 (set by INTRO's
// body, which is skipped).
constexpr std::size_t kIntro1MarkerX = 0x72C;
constexpr std::size_t kIntro1MarkerY = 0x730;
constexpr std::size_t kIntro1MarkerZ = 0x734;

// Where CJ lands once the opening is skipped: outside his house on Grove
// Street.
constexpr Vector3 kGroveStreet = {2495.0f, -1687.0f, 13.5f};
constexpr float kFadeInSeconds = 1.0f;

// INTRO1 is launched by a story thread once CJ stands, on foot and in
// control, within a metre of its marker. Until it starts, the marker follows
// CJ, in case he is nudged away from it.
bool is_intro1_pending = false;

using StartNewScriptFn = RunningScript*(__cdecl*)(std::uint8_t*);
core::Address original_start_new_script = 0;

bool Matches(const std::uint8_t* mission, std::span<const ScmMatch> sig) {
  for (const ScmMatch& match : sig) {
    const bool is_different =
        std::memcmp(mission + match.offset, match.bytes.data(),
                    match.bytes.size()) != 0;
    if (is_different) {
      return false;
    }
  }
  return true;
}

// Continues the fresh mission thread as if its body had just returned.
void SkipBody(RunningScript& script, std::uint8_t* mission) {
  script.stack_pointer = 0;
  script.ip = mission + kAfterBodyOffset;
}

// Continues the fresh mission thread in its passed routine, as if the body
// had just called it; the routine's `return` then runs the normal cleanup.
void PassFromStart(RunningScript& script, std::uint8_t* mission,
                   std::size_t passed_offset) {
  script.stack[0] = mission + kAfterBodyOffset;
  script.stack_pointer = 1;
  script.ip = mission + passed_offset;
}

void MoveIntro1MarkerToPlayer() {
  const Vector3 player = PlayerPosition();
  ScriptGlobalFloat(kIntro1MarkerX) = player.x;
  ScriptGlobalFloat(kIntro1MarkerY) = player.y;
  ScriptGlobalFloat(kIntro1MarkerZ) = player.z;
}

void FollowPlayerUntilIntro1() {
  if (!is_intro1_pending) {
    return;
  }
  MoveIntro1MarkerToPlayer();
}

void SkipIntro(RunningScript& script, std::uint8_t* mission) {
  SkipBody(script, mission);
  // Put the INTRO1 marker under CJ so the story thread starts INTRO1 at
  // once, which is then skipped too.
  MoveIntro1MarkerToPlayer();
  is_intro1_pending = true;
  core::Log("prologue: skipped INTRO, INTRO1 marker follows CJ");
}

void SkipIntro1(RunningScript& script, std::uint8_t* mission) {
  is_intro1_pending = false;
  PassFromStart(script, mission, kIntro1PassedOffset);
  const bool has_moved = TeleportPlayer(kGroveStreet);
  FadeIn(kFadeInSeconds);
  core::Log("prologue: passed INTRO1, CJ on Grove Street (moved=%d)",
            static_cast<int>(has_moved));
}

RunningScript* __cdecl StartMissionScript(std::uint8_t* mission) {
  auto* script =
      core::FromAddress<StartNewScriptFn>(original_start_new_script)(mission);
  core::Log("mission started: %.8s",
            core::FromAddress<const char*>(core::AddressOf(mission + 3)));
  if (!script) {
    return script;
  }
  if (Matches(mission, kIntroSignature)) {
    SkipIntro(*script, mission);
  } else if (Matches(mission, kIntro1Signature)) {
    SkipIntro1(*script, mission);
  }
  return script;
}

}  // namespace

bool InstallPrologueSkip() {
  const bool has_mission_hook =
      core::RedirectCall("start mission", address::kStartMissionNewScriptCall,
                         &StartMissionScript, &original_start_new_script);
  const bool has_frame_hook = RunEveryFrame(&FollowPlayerUntilIntro1);
  return has_mission_hook && has_frame_hook;
}

}  // namespace multiverse::sa
