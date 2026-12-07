#include "core/geo.h"

#include <algorithm>
#include <cmath>

namespace hud::geo {

float wrap360(float deg) {
  float r = std::fmod(deg, 360.0f);
  if (r < 0) r += 360.0f;
  return r >= 360.0f ? 0.0f : r;
}

float angleDiff(float fromDeg, float toDeg) {
  float d = wrap360(toDeg - fromDeg);
  return d > 180.0f ? d - 360.0f : d;
}

float headingFromForward(Vec3 f) { return wrap360(radToDeg(std::atan2(f.x, -f.z))); }

float yawFromForward(Vec3 f) { return std::atan2(-f.x, -f.z); }

float pitchFromForward(Vec3 f) {
  const float len = std::sqrt(f.x * f.x + f.y * f.y + f.z * f.z);
  if (len <= 0) return 0;
  return std::asin(std::clamp(f.y / len, -1.0f, 1.0f));
}

}  // namespace hud::geo
