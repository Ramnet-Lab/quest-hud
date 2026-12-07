#pragma once

#include "core/math.h"

namespace hud::geo {

// Wraps any angle into [0, 360).
float wrap360(float deg);

// Shortest signed difference to - from, in (-180, 180].
float angleDiff(float fromDeg, float toDeg);

// Compass-style heading (clockwise from the space's -Z axis) of a direction.
// Facing -Z gives 0, facing +X gives 90.
float headingFromForward(Vec3 forward);

// Yaw (radians, about +Y, positive turns left) and pitch (radians) of a direction.
float yawFromForward(Vec3 forward);
float pitchFromForward(Vec3 forward);

}  // namespace hud::geo
