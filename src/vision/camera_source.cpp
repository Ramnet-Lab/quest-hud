#include "vision/camera_source.h"

#include <cmath>

namespace hud {

Vec3 pixelToWorld(const CameraFrame& f, float u, float v) {
  const Vec3 local{(u - f.cx) / f.fx, -(v - f.cy) / f.fy, -1};
  const Vec3 w = rotate(f.pose.orientation, local);
  const float n = std::sqrt(w.x * w.x + w.y * w.y + w.z * w.z);
  return w * (1.0f / n);
}

std::optional<std::pair<float, float>> worldToPixel(const CameraFrame& f, Vec3 dir) {
  const Quat q = f.pose.orientation;
  const Vec3 d = rotate({-q.x, -q.y, -q.z, q.w}, dir);
  if (d.z >= -1e-6f) return std::nullopt;
  return std::pair{f.cx + f.fx * (d.x / -d.z), f.cy - f.fy * (d.y / -d.z)};
}

}  // namespace hud
