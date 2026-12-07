#include "drone/drone_camera.h"

#include <cmath>

namespace hud {
namespace {

constexpr double kDeg = 3.14159265358979323846 / 180;

// Camera ray in east/north/up for image position (u, v).
void rayFor(const DroneTelemetry& t, double u, double v, double& e, double& n, double& up) {
  const double yaw = t.gimbalYaw * kDeg, pitch = t.gimbalPitch * kDeg;
  // Camera axes in ENU: forward f, right r, image-down d.
  const double fe = std::sin(yaw) * std::cos(pitch), fn = std::cos(yaw) * std::cos(pitch), fu = std::sin(pitch);
  const double re = std::cos(yaw), rn = -std::sin(yaw);
  const double de = std::sin(yaw) * std::sin(pitch), dn = std::cos(yaw) * std::sin(pitch), du = -std::cos(pitch);
  const double x = u * std::tan(t.hfov * kDeg / 2), y = v * std::tan(t.vfov * kDeg / 2);
  e = fe + x * re + y * de;
  n = fn + x * rn + y * dn;
  up = fu + y * du;
}

}  // namespace

std::optional<GroundHit> droneGroundPoint(const DroneTelemetry& t, double u, double v) {
  if (t.alt <= 0.5) return std::nullopt;
  double e, n, up;
  rayFor(t, u, v, e, n, up);
  if (up >= -1e-6) return std::nullopt;
  const double k = t.alt / -up;  // ray length scale to reach the ground
  const double de = e * k, dn = n * k;
  const double horizontal = std::hypot(de, dn);
  if (horizontal > kDroneMaxGroundRange) return std::nullopt;
  GroundHit h;
  h.pos = mercator::offsetMetres(t.pos, de, dn);
  h.range = std::sqrt(horizontal * horizontal + t.alt * t.alt);
  h.bearing = std::fmod(std::atan2(de, dn) / kDeg + 360, 360);
  return h;
}

std::array<LatLon, 4> droneFootprint(const DroneTelemetry& t) {
  const double corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
  std::array<LatLon, 4> out;
  for (int i = 0; i < 4; ++i) {
    if (const auto h = droneGroundPoint(t, corners[i][0], corners[i][1])) {
      out[i] = h->pos;
      continue;
    }
    double e, n, up;
    rayFor(t, corners[i][0], corners[i][1], e, n, up);
    const double len = std::hypot(e, n);
    const double s = len > 1e-9 ? kDroneMaxGroundRange / len : 0;
    out[i] = mercator::offsetMetres(t.pos, e * s, n * s);
  }
  return out;
}

}  // namespace hud
