// The one name San Andreas and its peer meet under. The peer creates the
// region and stores its process id as its channel's writer; the host only
// opens what already exists, so without a peer it maps nothing.
#ifndef BRIDGE_REGION_NAME_H_
#define BRIDGE_REGION_NAME_H_

namespace bridge {

inline constexpr wchar_t kRegionName[] = L"Local\\gta_multiverse_bridge";

}  // namespace bridge

#endif  // BRIDGE_REGION_NAME_H_
