// multiverse_rtx_live.dll: applies the Remix options file and lights the
// path-traced world with the game's sun and lamps.

#include <windows.h>

#include <cstdint>
#include <filesystem>
#include <memory>

#include "core/files/log.h"
#include "core/files/paths.h"
#include "core/files/shadow_copy.h"
#include "core/memory/memory.h"
#include "sa/addresses.h"
#include "sa/rtx/lamps.h"
#include "sa/rtx/live_api.h"
#include "sa/rtx/remix_abi.h"
#include "sa/rtx/settings.h"
#include "sa/rtx/sun.h"

namespace multiverse::rtx {
namespace {

constexpr ULONGLONG kWatchIntervalMs = 500;
constexpr ULONGLONG kRateIntervalMs = 5000;
constexpr double kMsPerSecond = 1000.0;

struct Live {
  Live(const RemixInterface& remix, const std::filesystem::path& plugins)
      : api(remix), ini(plugins / L"multiverse_rtx.ini"), sun(api), lamps(api) {
  }

  RemixInterface api;
  std::filesystem::path ini;
  Sun sun;
  Lamps lamps;
  Settings settings;
  std::uint64_t ini_time = 0;
  ULONGLONG last_watch = 0;
  ULONGLONG rate_start = 0;
  int frames = 0;
};

std::unique_ptr<Live> live;
bool has_given_up = false;

// The bridge's d3d9.dll beside the game, not the system one.
void Connect(const std::filesystem::path& plugins) {
  core::AppendLog(plugins / L"multiverse_rtx.log");
  const HMODULE bridge =
      GetModuleHandleW((core::GameDirectory() / L"d3d9.dll").wstring().c_str());
  const auto initialize =
      bridge ? core::FunctionFrom<InitializeLibraryFn>(
                   GetProcAddress(bridge, "remixapi_InitializeLibrary"))
             : nullptr;
  if (!initialize) {
    has_given_up = true;
    core::Log("rtx: no Remix bridge here");
    return;
  }
  const InitializeInfo info = {.type = StructType::kInitializeLibrary,
                               .next = nullptr,
                               .version = kApiVersion};
  RemixInterface api = {};
  const RemixResult result = initialize(&info, &api);
  const bool has_failed = result != 0;
  if (has_failed) {
    has_given_up = true;
    core::Log(
        "rtx: remixapi_InitializeLibrary failed with %d; is exposeRemixApi = "
        "True in bridge.conf and .trex\\bridge.conf?",
        result);
    return;
  }
  live = std::make_unique<Live>(api, plugins);
  core::Log("rtx: connected to Remix");
}

void ReloadSettings(Live& state) {
  const ULONGLONG now = GetTickCount64();
  const bool is_too_soon = now - state.last_watch < kWatchIntervalMs;
  if (is_too_soon) {
    return;
  }
  state.last_watch = now;
  const std::uint64_t time = core::WriteTime(state.ini);
  const bool is_unchanged = time == state.ini_time;
  if (is_unchanged) {
    return;
  }
  state.ini_time = time;
  state.settings = LoadSettings(state.ini);
  for (const auto& [key, value] : state.settings.options) {
    const RemixResult result =
        state.api.set_config_variable(key.c_str(), value.c_str());
    core::Log("rtx: %s = %s (%d)", key.c_str(), value.c_str(), result);
  }
}

// Logs the frame rate, so a change of options can be measured as it is made.
void LogFrameRate(Live& state) {
  ++state.frames;
  const ULONGLONG now = GetTickCount64();
  const ULONGLONG elapsed = now - state.rate_start;
  const bool is_too_soon = elapsed < kRateIntervalMs;
  if (is_too_soon) {
    return;
  }
  core::Log("rtx: %.1f fps", static_cast<double>(state.frames) * kMsPerSecond /
                                 static_cast<double>(elapsed));
  state.rate_start = now;
  state.frames = 0;
}

}  // namespace
}  // namespace multiverse::rtx

void MultiverseRtxFrame(const wchar_t* plugins) {
  using multiverse::rtx::live;
  const bool has_device = *multiverse::core::FromAddress<void**>(
                              multiverse::sa::address::kD3D9Device) != nullptr;
  const bool is_off = !has_device || multiverse::rtx::has_given_up;
  if (is_off) {
    return;
  }
  if (!live) {
    multiverse::rtx::Connect(plugins);
    return;
  }
  multiverse::rtx::ReloadSettings(*live);
  multiverse::rtx::LogFrameRate(*live);
  live->sun.Draw(live->settings);
  live->lamps.Draw(live->settings, live->sun.Darkness());
}

void MultiverseRtxStop() {
  multiverse::rtx::live.reset();
}
