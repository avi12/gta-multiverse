// The part of the RTX Remix C API (remixapi 0.6, Remix 1.6.1) used here. No SDK
// header is vendored: these layouts and table slots were read from the shipped
// bridge (d3d9.dll) and runtime (.trex\d3d9.dll). See CLAUDE.md beside this.

#ifndef GTA_MULTIVERSE_SRC_SA_RTX_REMIX_ABI_H_
#define GTA_MULTIVERSE_SRC_SA_RTX_REMIX_ABI_H_

#include <cstddef>
#include <cstdint>

namespace multiverse::rtx {

// remixapi_ErrorCode: zero is success.
using RemixResult = int;
using LightHandle = void*;

enum class StructType : std::uint32_t {
  kInitializeLibrary = 1,
  kLight = 6,
  kDistantLight = 7,
  kSphereLight = 11,
};

struct InitializeInfo {
  StructType type;
  void* next;
  std::uint64_t version;
};

inline constexpr std::uint64_t kApiVersion = std::uint64_t{6} << 16;

struct LightInfo {
  StructType type;
  const void* next;
  std::uint64_t hash;
  float radiance[3];
};

struct DistantLightInfo {
  StructType type;
  const void* next;
  float direction[3];  // The way the light travels.
  float angular_diameter_degrees;
  float volumetric_scale;
};

struct SphereLightInfo {
  StructType type;
  const void* next;
  float position[3];
  float radius;
  std::uint32_t has_shaping;
  float shaping_direction[3];
  float shaping_cone_degrees;
  float shaping_softness;
  float shaping_focus;
  float volumetric_scale;
};

// The sizes the bridge copies.
inline constexpr std::size_t kLightInfoSize = 0x20;
inline constexpr std::size_t kDistantLightSize = 0x1C;
inline constexpr std::size_t kSphereLightSize = 0x38;
inline constexpr std::size_t kInterfaceSlots = 22;
inline constexpr std::size_t kUnusedSlots = 11;

static_assert(sizeof(LightInfo) == kLightInfoSize);
static_assert(sizeof(DistantLightInfo) == kDistantLightSize);
static_assert(sizeof(SphereLightInfo) == kSphereLightSize);

// remixapi_Interface. Slots the bridge leaves null, or that are not used here,
// are untyped.
struct RemixInterface {
  void* shutdown;
  void* create_material;
  void* destroy_material;
  void* create_mesh;
  void* destroy_mesh;
  void* setup_camera;
  void* draw_instance;
  RemixResult(__stdcall* create_light)(const LightInfo* info,
                                       LightHandle* handle);
  RemixResult(__stdcall* destroy_light)(LightHandle handle);
  RemixResult(__stdcall* draw_light)(LightHandle handle);
  RemixResult(__stdcall* set_config_variable)(const char* key,
                                              const char* value);
  void* unused[kUnusedSlots];
};

static_assert(sizeof(RemixInterface) == kInterfaceSlots * sizeof(void*));

using InitializeLibraryFn = RemixResult(__stdcall*)(const InitializeInfo* info,
                                                    RemixInterface* api);

}  // namespace multiverse::rtx

#endif  // GTA_MULTIVERSE_SRC_SA_RTX_REMIX_ABI_H_
