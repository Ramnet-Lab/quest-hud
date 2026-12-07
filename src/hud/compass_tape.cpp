#include "hud/compass_tape.h"

#include <cmath>
#include <cstdio>

#include "core/geo.h"

namespace hud {

std::optional<float> CompassTape::xFor(float bearingDeg, float headingDeg) const {
  const float offset = geo::angleDiff(headingDeg, bearingDeg);
  if (std::fabs(offset) > span_ / 2) return std::nullopt;
  return width_ / 2 + offset * (width_ / span_);
}

std::vector<CompassTape::Tick> CompassTape::ticks(float headingDeg) const {
  std::vector<Tick> out;
  const int first = static_cast<int>(std::floor((headingDeg - span_ / 2) / 5.0f)) * 5;
  const int last = static_cast<int>(std::ceil((headingDeg + span_ / 2) / 5.0f)) * 5;
  for (int b = first; b <= last; b += 5) {
    const int bearing = static_cast<int>(geo::wrap360(static_cast<float>(b)));
    const auto x = xFor(static_cast<float>(bearing), headingDeg);
    if (!x) continue;
    const bool major = bearing % 15 == 0;
    out.push_back({static_cast<float>(bearing), *x, major, major ? labelFor(bearing) : ""});
  }
  return out;
}

std::string CompassTape::labelFor(int bearingDeg) {
  static const char* kPoints[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const int b = static_cast<int>(geo::wrap360(static_cast<float>(bearingDeg)));
  if (b % 45 == 0) return kPoints[b / 45];
  char buf[8];
  std::snprintf(buf, sizeof buf, "%03d", b);
  return buf;
}

}  // namespace hud
