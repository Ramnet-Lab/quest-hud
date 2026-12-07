#pragma once

#include <optional>

namespace hud {

// Which of `count` equal sectors a thumbstick points at. Sector 0 is
// straight up, increasing clockwise. nullopt inside the dead zone.
std::optional<int> radialSector(float stickX, float stickY, int count, float deadZone = 0.5f);

}  // namespace hud
