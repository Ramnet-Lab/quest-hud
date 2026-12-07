#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "nav/web_mercator.h"

namespace hud {

// One telemetry report from a drone bridge (the DJI bridge app, or anything
// else that speaks the same JSON). Angles in degrees, distances in metres.
//
//   {"t":"tel","name":"Mini 3","lat":..,"lon":..,"alt":..,"hdg":..,
//    "gp":-30,"gy":120,"hfov":82.1,"vfov":52.3,"spd":3.2,"bat":76,
//    "sats":14,"fly":true,"home":[lat,lon]}
//
// alt is height above the take-off point, which the HUD treats as ground
// level everywhere nearby (no terrain model). gy is the gimbal's true yaw;
// gp its pitch, negative looking down.
struct DroneTelemetry {
  std::string name = "UAV";
  LatLon pos;
  double alt = 0;
  double heading = 0;     // aircraft true heading
  double gimbalPitch = 0; // negative = down
  double gimbalYaw = 0;   // true bearing the camera points at
  double hfov = 82, vfov = 52;
  double speed = 0;       // horizontal, m/s
  int battery = -1;       // percent; -1 unknown
  int satellites = -1;
  bool flying = false;
  std::optional<LatLon> home;
};

std::optional<DroneTelemetry> parseDroneTelemetry(std::string_view json);

}  // namespace hud
