#include "drone/drone_commands.h"

#include <cstdio>
#include <cstdlib>

#include "drone/drone_spotter.h"
#include "nav/mgrs.h"

namespace hud {

std::string droneCommand(const Command& c, DroneSpotter& drone, Affiliation affiliation) {
  const std::string verb = c.args.empty() ? "status" : c.args[0];
  if ((verb == "spot" && c.args.size() == 3) || (verb == "aim" && c.args.size() == 3)) {
    drone.setCrosshair(std::strtod(c.args[1].c_str(), nullptr), std::strtod(c.args[2].c_str(), nullptr));
    if (verb == "aim") return "crosshair " + c.args[1] + " " + c.args[2];
  }
  if (verb == "spot" && (c.args.size() == 1 || c.args.size() == 3)) return drone.place(affiliation);
  if (verb == "status") {
    const DroneLink& link = drone.link();
    const auto& t = drone.telemetry();
    char buf[320];
    if (!t) {
      std::snprintf(buf, sizeof buf, "drone: no data on UDP %d", link.port());
      return buf;
    }
    std::snprintf(buf, sizeof buf,
                  "%s %s at %s, %.0f m AGL, hdg %.0f, gimbal %.0f/%.0f, %.1f m/s, battery %d%%, %d sats, %s, video %s "
                  "(%d reports, %d frames)",
                  t->name.c_str(), drone.live() ? "live" : "STALE", toMgrs(t->pos).c_str(), t->alt, t->heading,
                  t->gimbalYaw, t->gimbalPitch, t->speed, t->battery, t->satellites, t->flying ? "flying" : "landed",
                  link.videoLive() ? "live" : "none", link.reports(), link.frames());
    return buf;
  }
  return "error: drone status | spot [u v] | aim <u> <v>";
}

}  // namespace hud
