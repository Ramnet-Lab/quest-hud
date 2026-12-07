#include "core/math.h"

#include <cmath>

namespace hud {

Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Quat operator*(Quat a, Quat b) {
  return {
      a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
      a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
      a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
      a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
  };
}

Vec3 rotate(Quat q, Vec3 v) {
  const Vec3 u{q.x, q.y, q.z};
  const Vec3 t = cross(u, v) * 2.0f;
  return v + t * q.w + cross(u, t);
}

Quat quatFromYawPitch(float yawRad, float pitchRad) {
  const Quat yaw{0, std::sin(yawRad / 2), 0, std::cos(yawRad / 2)};
  const Quat pitch{std::sin(pitchRad / 2), 0, 0, std::cos(pitchRad / 2)};
  return yaw * pitch;
}

}  // namespace hud
