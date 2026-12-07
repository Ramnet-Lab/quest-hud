#include "nav/geo_frame.h"

#include <cmath>

#include "core/geo.h"

namespace hud {

GeoFrame::GeoFrame(const Pose& head, HeadingFix heading, GeoFix fix)
    : head_(head), origin_{fix.latitude, fix.longitude}, valid_(heading.valid && fix.valid) {
  offsetDeg_ = heading.trueDeg - geo::headingFromForward(forward(head));
}

double GeoFrame::trueBearing(Vec3 dir) const { return geo::wrap360(geo::headingFromForward(dir) + offsetDeg_); }

Vec3 GeoFrame::worldDirection(double trueBearing, double elevation) const {
  const float h = degToRad(static_cast<float>(trueBearing) - offsetDeg_);
  const float c = std::cos(static_cast<float>(elevation));
  // headingFromForward: -Z is 0 degrees, +X is 90.
  return {std::sin(h) * c, std::sin(static_cast<float>(elevation)), -std::cos(h) * c};
}

LatLon GeoFrame::project(Vec3 dir, double range) const {
  const double b = trueBearing(dir) * 3.14159265358979323846 / 180;
  return mercator::offsetMetres(origin_, range * std::sin(b), range * std::cos(b));
}

Vec3 GeoFrame::directionTo(LatLon p, float eyeHeight) const {
  const double d = distanceMetres(origin_, p);
  const double elevation = d > 0.5 ? std::atan2(-eyeHeight, d) : -1.5;
  return worldDirection(bearingDeg(origin_, p), elevation);
}

}  // namespace hud
