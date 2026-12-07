#pragma once

#include <string>

#include "core/command.h"
#include "spot/spot.h"

namespace hud {

class DroneSpotter;

//   drone status            link, position, height, gimbal, battery
//   drone spot [u v]        spot under the crosshair, or at image position u v (-1..1)
//   drone aim <u> <v>       move the crosshair
std::string droneCommand(const Command& c, DroneSpotter& drone, Affiliation affiliation);

}  // namespace hud
