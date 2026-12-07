#include "core/radial.h"

#include <cmath>

#include "core/geo.h"

namespace hud {

std::optional<int> radialSector(float x, float y, int count, float deadZone) {
  if (count <= 0 || std::sqrt(x * x + y * y) < deadZone) return std::nullopt;
  const float sectorDeg = 360.0f / static_cast<float>(count);
  // Clockwise from up; shift by half a sector so sector 0 is centred on up.
  const float angle = geo::wrap360(radToDeg(std::atan2(x, y)) + sectorDeg / 2);
  return static_cast<int>(angle / sectorDeg) % count;
}

}  // namespace hud
