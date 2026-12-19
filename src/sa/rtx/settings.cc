// Reads the ini with the Win32 profile functions.

#include "sa/rtx/settings.h"

#include <windows.h>

#include <cstdlib>
#include <iterator>

namespace multiverse::rtx {
namespace {

constexpr DWORD kSectionSize = 8192;

float Number(const std::filesystem::path& file, const wchar_t* key,
             float fallback) {
  wchar_t text[32] = {};
  GetPrivateProfileStringW(L"Lights", key, L"", text,
                           static_cast<DWORD>(std::size(text)), file.c_str());
  return text[0] == L'\0' ? fallback : std::wcstof(text, nullptr);
}

}  // namespace

Settings LoadSettings(const std::filesystem::path& file) {
  Settings settings;
  settings.sun = Number(file, L"Sun", settings.sun);
  settings.moon = Number(file, L"Moon", settings.moon);
  settings.lamp = Number(file, L"Lamp", settings.lamp);
  settings.sun_angle_degrees =
      Number(file, L"SunAngle", settings.sun_angle_degrees);
  settings.lamp_radius = Number(file, L"LampRadius", settings.lamp_radius);

  std::string section(kSectionSize, '\0');
  GetPrivateProfileSectionA("Options", section.data(), kSectionSize,
                            file.string().c_str());
  for (const char* line = section.c_str(); *line != '\0';
       line += std::string_view(line).size() + 1) {
    const std::string_view entry(line);
    const std::size_t equals = entry.find('=');
    const bool is_option =
        entry.front() != ';' && equals != std::string_view::npos;
    if (is_option) {
      settings.options.emplace_back(entry.substr(0, equals),
                                    entry.substr(equals + 1));
    }
  }
  return settings;
}

}  // namespace multiverse::rtx
