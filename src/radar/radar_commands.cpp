#include "radar/radar_commands.h"

#include <cstdio>
#include <cstdlib>

#include "radar/radar_scene.h"
#include "radar/radar_source.h"

namespace hud {

std::string radarCommand(const Command& c, RadarScene& scene, const RadarSource& source) {
  const std::string verb = c.args.empty() ? "status" : c.args[0];
  if (verb == "on" || verb == "off") {
    scene.enabled = verb == "on";
    return scene.enabled ? "radar view on" : "radar view off";
  }
  if (verb == "range") {
    const float m = c.args.size() == 2 ? std::strtof(c.args[1].c_str(), nullptr) : 0;
    if (m < 1 || m > 200) return "error: radar range <1..200 m>";
    scene.setRange(m);
    return "radar range " + c.args[1] + " m";
  }
  if (verb == "status") {
    char buf[160];
    std::snprintf(buf, sizeof buf, "radar view %s, %s on UDP %d, %d frames, %zu points, %zu tracks, range %.0f m",
                  scene.enabled ? "on" : "off", source.live() ? "live" : "no data", source.port(), source.frames(),
                  scene.points().size(), scene.tracks().size(), scene.range());
    return buf;
  }
  return "error: radar on|off|range <m>|status";
}

}  // namespace hud
