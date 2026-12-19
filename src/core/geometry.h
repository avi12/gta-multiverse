// The 3D types both the game integration and the portals speak.

#ifndef GTA_MULTIVERSE_SRC_CORE_GEOMETRY_H_
#define GTA_MULTIVERSE_SRC_CORE_GEOMETRY_H_

#include <cmath>

namespace multiverse::core {

// Laid out like the games' own vectors.
struct Vector3 {
  float x;
  float y;
  float z;
};
static_assert(sizeof(Vector3) == 3 * sizeof(float));

inline Vector3 Add(const Vector3& lhs, const Vector3& rhs) {
  return {lhs.x + rhs.x, lhs.y + rhs.y, lhs.z + rhs.z};
}

inline Vector3 Subtract(const Vector3& lhs, const Vector3& rhs) {
  return {lhs.x - rhs.x, lhs.y - rhs.y, lhs.z - rhs.z};
}

inline Vector3 Scale(const Vector3& vector, float factor) {
  return {vector.x * factor, vector.y * factor, vector.z * factor};
}

inline float Dot(const Vector3& lhs, const Vector3& rhs) {
  return lhs.x * rhs.x + lhs.y * rhs.y + lhs.z * rhs.z;
}

inline Vector3 Cross(const Vector3& lhs, const Vector3& rhs) {
  return {lhs.y * rhs.z - lhs.z * rhs.y, lhs.z * rhs.x - lhs.x * rhs.z,
          lhs.x * rhs.y - lhs.y * rhs.x};
}

inline float Length(const Vector3& vector) {
  return std::sqrt(Dot(vector, vector));
}

// The unit vector along `vector`, which must not be zero.
inline Vector3 Normalized(const Vector3& vector) {
  const float length = Length(vector);
  return {vector.x / length, vector.y / length, vector.z / length};
}

// To and from the float[3] the C interfaces between modules carry.
inline Vector3 Load(const float* values) {
  return {values[0], values[1], values[2]};
}

inline void Store(const Vector3& vector, float* values) {
  values[0] = vector.x;
  values[1] = vector.y;
  values[2] = vector.z;
}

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
