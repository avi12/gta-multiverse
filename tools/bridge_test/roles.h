// The two processes of the test and the phase they end with.
#ifndef BRIDGE_TEST_ROLES_H_
#define BRIDGE_TEST_ROLES_H_

#include <string>

#include "bridge/protocol.h"
#include "bridge/shared_region.h"

namespace bridge_test {

// x86: owns a D3D9 device, starts the peer and drives the frames.
int RunHost(const std::wstring& peer_path);

// x64: owns a D3D12 device and sends each host picture back through it.
int RunPeer(const std::wstring& region_name);

// Both sides at once write and read as fast as they can, checking that no
// pose or picture is ever torn.
bool RunStress(const bridge::SharedRegion& region, bridge::Side self);

}  // namespace bridge_test

#endif  // BRIDGE_TEST_ROLES_H_
