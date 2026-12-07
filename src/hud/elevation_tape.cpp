#include "hud/elevation_tape.h"

#include <cmath>
#include <cstdio>

namespace hud {

std::optional<float> ElevationTape::yFor(float elevationDeg, float pitchDeg) const {
  const float offset = elevationDeg - pitchDeg;
  if (std::fabs(offset) > span_ / 2) return std::nullopt;
  return height_ / 2 - offset * (height_ / span_);
}

std::vector<ElevationTape::Tick> ElevationTape::ticks(float pitchDeg) const {
  std::vector<Tick> out;
  const int first = static_cast<int>(std::floor((pitchDeg - span_ / 2) / 5.0f)) * 5;
  const int last = static_cast<int>(std::ceil((pitchDeg + span_ / 2) / 5.0f)) * 5;
  for (int e = first; e <= last; e += 5) {
    if (e < -90 || e > 90) continue;
    const auto y = yFor(static_cast<float>(e), pitchDeg);
    if (!y) continue;
    const bool major = e % 10 == 0;
    out.push_back({e, *y, major, major ? labelFor(e) : ""});
  }
  return out;
}

std::string ElevationTape::labelFor(int e) {
  if (e == 0) return "0";
  char buf[8];
  std::snprintf(buf, sizeof buf, "%+d", e);
  return buf;
}

}  // namespace hud
