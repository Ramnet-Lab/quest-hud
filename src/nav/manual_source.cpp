#include "nav/manual_source.h"

#include <cmath>

#include "core/geo.h"

namespace hud {

void ManualSource::update(const Pose& head, float /*dt*/) {
  heading_.trueDeg = geo::wrap360(geo::headingFromForward(forward(head)) + northOffsetDeg_);
  heading_.valid = true;

  if (!start_) return;
  // Horizontal displacement from the tracking origin, turned into metres
  // east and north using the same north offset as the heading.
  const Vec3 walked{head.position.x, 0, head.position.z};
  const double dist = std::sqrt(walked.x * walked.x + walked.z * walked.z);
  LatLon here = *start_;
  if (dist > 0) {
    const double bearing = degToRad(geo::headingFromForward(walked) + northOffsetDeg_);
    here = mercator::offsetMetres(*start_, dist * std::sin(bearing), dist * std::cos(bearing));
  }
  fix_ = {here.lat, here.lon, 10.0f, true};
}

}  // namespace hud
