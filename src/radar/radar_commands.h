#pragma once

#include <string>

#include "core/command.h"

namespace hud {

class RadarScene;
class RadarSource;

//   radar on|off       radar returns drawn in view (the RADAR app shows a scope either way)
//   radar range <m>    ignore returns beyond this
//   radar status
std::string radarCommand(const Command& c, RadarScene& scene, const RadarSource& source);

}  // namespace hud
