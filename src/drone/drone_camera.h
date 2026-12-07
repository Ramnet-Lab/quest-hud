#pragma once

#include <array>
#include <optional>

#include "drone/drone_telemetry.h"

namespace hud {

// Where the drone camera looks on the ground, from its position, height and
// gimbal angles. Flat ground at take-off height; no terrain.

struct GroundHit {
  LatLon pos;
  double range = 0;    // slant range from the camera, metres
  double bearing = 0;  // true bearing from the drone
};

inline constexpr double kDroneMaxGroundRange = 3000;  // metres from the drone

// The ground point seen at image position (u, v), each -1..1 from the
// centre (u right, v down). nullopt when that ray misses the ground (at or
// above the horizon, or farther than kDroneMaxGroundRange).
std::optional<GroundHit> droneGroundPoint(const DroneTelemetry& t, double u = 0, double v = 0);

// The camera footprint on the ground: top-left, top-right, bottom-right,
// bottom-left. A corner above the horizon is clamped to the maximum range
// along its bearing, so the shape stays drawable.
std::array<LatLon, 4> droneFootprint(const DroneTelemetry& t);

}  // namespace hud
