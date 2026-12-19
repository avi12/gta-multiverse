// DXGI says whether the display is HDR; the display configuration says how
// bright its SDR white is.
#include "capture/hdr/display.h"

#include <dxgi1_6.h>
#include <windows.h>
#include <winrt/base.h>

#include <cwchar>
#include <optional>
#include <vector>

namespace capture {
namespace {

// Windows' default SDR brightness, 200 nits, for a display that will not say.
constexpr float kDefaultWhite = 2.5F;
// DISPLAYCONFIG_SDR_WHITE_LEVEL counts thousandths of 80 nits.
constexpr float kWhiteLevelUnit = 1000.0F;

std::optional<DXGI_OUTPUT_DESC1> OutputOf(HMONITOR monitor) {
  winrt::com_ptr<IDXGIFactory1> factory;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(factory.put())))) {
    return std::nullopt;
  }

  winrt::com_ptr<IDXGIAdapter1> adapter;
  for (UINT i_adapter = 0;
       SUCCEEDED(factory->EnumAdapters1(i_adapter, adapter.put()));
       ++i_adapter) {
    winrt::com_ptr<IDXGIOutput> output;
    for (UINT i_output = 0;
         SUCCEEDED(adapter->EnumOutputs(i_output, output.put())); ++i_output) {
      const auto modern = output.try_as<IDXGIOutput6>();
      DXGI_OUTPUT_DESC1 description{};
      const bool is_wanted = modern &&
                             SUCCEEDED(modern->GetDesc1(&description)) &&
                             description.Monitor == monitor;
      if (is_wanted) {
        return description;
      }

      output = nullptr;
    }

    adapter = nullptr;
  }

  return std::nullopt;
}

bool IsSource(const DISPLAYCONFIG_PATH_INFO& path, const wchar_t* device) {
  DISPLAYCONFIG_SOURCE_DEVICE_NAME name{};
  name.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME;
  name.header.size = sizeof(name);
  name.header.adapterId = path.sourceInfo.adapterId;
  name.header.id = path.sourceInfo.id;
  return DisplayConfigGetDeviceInfo(&name.header) == ERROR_SUCCESS &&
         std::wcscmp(name.viewGdiDeviceName, device) == 0;
}

float WhiteOf(const wchar_t* device) {
  UINT32 path_count = 0;
  UINT32 mode_count = 0;
  const bool is_sized =
      GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &path_count,
                                  &mode_count) == ERROR_SUCCESS;
  if (!is_sized) {
    return kDefaultWhite;
  }

  std::vector<DISPLAYCONFIG_PATH_INFO> paths(path_count);
  std::vector<DISPLAYCONFIG_MODE_INFO> modes(mode_count);
  const bool is_queried =
      QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &path_count, paths.data(),
                         &mode_count, modes.data(), nullptr) == ERROR_SUCCESS;
  if (!is_queried) {
    return kDefaultWhite;
  }

  paths.resize(path_count);
  for (const DISPLAYCONFIG_PATH_INFO& path : paths) {
    if (!IsSource(path, device)) {
      continue;
    }

    DISPLAYCONFIG_SDR_WHITE_LEVEL level{};
    level.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL;
    level.header.size = sizeof(level);
    level.header.adapterId = path.targetInfo.adapterId;
    level.header.id = path.targetInfo.id;
    const bool is_told =
        DisplayConfigGetDeviceInfo(&level.header) == ERROR_SUCCESS &&
        level.SDRWhiteLevel != 0;
    return is_told ? static_cast<float>(level.SDRWhiteLevel) / kWhiteLevelUnit
                   : kDefaultWhite;
  }

  return kDefaultWhite;
}

}  // namespace

std::optional<float> HdrWhiteOf(HWND window) {
  const std::optional<DXGI_OUTPUT_DESC1> output =
      OutputOf(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST));
  const bool is_hdr = output && output->ColorSpace ==
                                    DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
  if (!is_hdr) {
    return std::nullopt;
  }

  return WhiteOf(output->DeviceName);
}

}  // namespace capture
