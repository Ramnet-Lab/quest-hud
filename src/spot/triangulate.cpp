#include "spot/triangulate.h"

#include <algorithm>
#include <cmath>

namespace hud {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kMetresPerDegLat = 111320.0;
}  // namespace

std::optional<LatLon> intersectBearings(const BearingLine& a, const BearingLine& b,
                                        const TriangulateLimits& limits) {
  // Local east/north metres around a.
  const double cosLat = std::cos(a.from.lat * kPi / 180);
  const double bx = (b.from.lon - a.from.lon) * kMetresPerDegLat * cosLat;
  const double by = (b.from.lat - a.from.lat) * kMetresPerDegLat;
  if (std::hypot(bx, by) < limits.minBaseline) return std::nullopt;

  const double ta = a.bearing * kPi / 180, tb = b.bearing * kPi / 180;
  const double ax = std::sin(ta), ay = std::cos(ta);  // unit direction east, north
  const double cx = std::sin(tb), cy = std::cos(tb);

  const double crossing = std::abs(std::asin(std::clamp(ax * cy - ay * cx, -1.0, 1.0))) * 180 / kPi;
  if (crossing < limits.minCrossing) return std::nullopt;

  // Solve t*(ax,ay) = (bx,by) + s*(cx,cy).
  const double det = ax * (-cy) - ay * (-cx);
  if (std::abs(det) < 1e-9) return std::nullopt;
  const double t = (bx * (-cy) - by * (-cx)) / det;
  const double s = (ax * by - ay * bx) / det;
  if (t <= 0 || s <= 0 || t > limits.maxRange || s > limits.maxRange) return std::nullopt;

  return mercator::offsetMetres(a.from, t * ax, t * ay);
}

}  // namespace hud
