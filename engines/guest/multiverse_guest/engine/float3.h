// Copyright 2026 gta-multiverse authors.
//
// The engine's vectors to and from the float[3] of engine_api.h.

#ifndef GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_FLOAT3_H_
#define GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_FLOAT3_H_

#include "common.h"

namespace multiverse_guest {

inline void Store(const CVector& vector, float* out) {
  out[0] = vector.x;
  out[1] = vector.y;
  out[2] = vector.z;
}

inline CVector Load(const float* values) {
  return {values[0], values[1], values[2]};
}

}  // namespace multiverse_guest

#endif  // GTA_MULTIVERSE_ENGINES_GUEST_ENGINE_FLOAT3_H_
