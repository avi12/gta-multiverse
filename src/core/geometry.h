// The 3D types both the game integration and the portals speak.

#ifndef GTA_MULTIVERSE_SRC_CORE_GEOMETRY_H_
#define GTA_MULTIVERSE_SRC_CORE_GEOMETRY_H_

namespace multiverse::core {

// Laid out like the games' own vectors.
struct Vector3 {
  float x;
  float y;
  float z;
};
static_assert(sizeof(Vector3) == 3 * sizeof(float));

// A camera: unit forward and up vectors, and the tangent of half its vertical
// field of view.
struct View {
  Vector3 position;
  Vector3 forward;
  Vector3 up;
  float tan_half_vertical_fov;
};

}  // namespace multiverse::core

#endif  // GTA_MULTIVERSE_SRC_CORE_GEOMETRY_H_
