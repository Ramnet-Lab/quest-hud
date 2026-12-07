#include "drone/drone_spotter.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "nav/mgrs.h"

namespace hud {

void DroneSpotter::update() {
  telemetry_ = link_.telemetry();
  live_ = link_.live();
}

void DroneSpotter::setCrosshair(double u, double v) {
  u_ = std::clamp(u, -1.0, 1.0);
  v_ = std::clamp(v, -1.0, 1.0);
}

std::optional<GroundHit> DroneSpotter::target() const {
  if (!telemetry_ || !live_) return std::nullopt;
  return droneGroundPoint(*telemetry_, u_, v_);
}

std::string DroneSpotter::place(Affiliation affiliation) {
  if (!telemetry_ || !live_) return "error: no drone telemetry";
  const auto hit = target();
  if (!hit) return "error: crosshair is not on the ground (above the horizon or too far)";
  Spot s;
  s.pos = hit->pos;
  s.bearing = hit->bearing;
  s.range = hit->range;
  s.affiliation = affiliation;
  s.method = SpotMethod::Drone;
  s.source = telemetry_->name;
  const Spot& added = store_.add(std::move(s));
  char buf[160];
  std::snprintf(buf, sizeof buf, "%s %s %s, %.0f m from %s", added.label.c_str(), affiliationName(added.affiliation),
                toMgrs(added.pos).c_str(), added.range, telemetry_->name.c_str());
  return buf;
}

bool DroneSpotter::handleInput(const InputEvents& in, float dt, Affiliation affiliation) {
  constexpr double kSpeed = 0.8;  // crosshair travel per second at full stick
  bool used = false;
  if (std::abs(in.leftX) > 0.15 || std::abs(in.leftY) > 0.15) {
    setCrosshair(u_ + in.leftX * kSpeed * dt, v_ - in.leftY * kSpeed * dt);  // stick up moves it up
    used = true;
  }
  if (in.select) {
    message_ = place(affiliation);
    used = true;
  } else if (in.confirm) {
    setCrosshair(0, 0);
    used = true;
  }
  return used;
}

}  // namespace hud
