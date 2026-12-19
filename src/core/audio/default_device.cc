// Asks MMDevice for the default playback device.

#include "core/audio/default_device.h"

#include <mmdeviceapi.h>
#include <objbase.h>
#include <windows.h>

namespace multiverse::core {

std::wstring DefaultPlaybackDevice() {
  std::wstring id;
  IMMDeviceEnumerator* devices = nullptr;
  const HRESULT created =
      CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                       IID_PPV_ARGS(&devices));
  const bool is_without_com = created == CO_E_NOTINITIALIZED;
  if (is_without_com) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);  // Ready next time.
  }
  if (FAILED(created)) {
    return id;
  }
  IMMDevice* device = nullptr;
  if (SUCCEEDED(devices->GetDefaultAudioEndpoint(eRender, eConsole, &device))) {
    LPWSTR name = nullptr;
    if (SUCCEEDED(device->GetId(&name))) {
      id = name;
      CoTaskMemFree(name);
    }
    device->Release();
  }
  devices->Release();
  return id;
}

}  // namespace multiverse::core
