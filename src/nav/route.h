#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "nav/web_mercator.h"

namespace hud {

enum class Turn {
  Depart, Straight, SlightLeft, Left, SharpLeft, SlightRight, Right, SharpRight, UTurn, Arrive, Other
};

// Signed angle of a turn in degrees (negative = left), for drawing arrows.
float turnAngle(Turn t);
const char* turnLabel(Turn t);  // short caps label, e.g. "LEFT"

// One manoeuvre and the stretch of route after it.
struct RouteStep {
  LatLon start;         // where the manoeuvre happens
  Turn turn = Turn::Other;
  std::string text;     // e.g. "Turn left onto High St"
  double distance = 0;  // metres from start to the next step
};

struct Route {
  std::vector<LatLon> path;  // full geometry
  std::vector<RouteStep> steps;
  double distance = 0;  // metres
  double duration = 0;  // seconds
};

struct RouteResult {
  std::optional<Route> route;
  std::string error;  // set when route is empty
};

// A routing service. compute() blocks; the Navigator calls it off the
// frame thread. Implementations: Google Routes API, OSRM.
class RouteProvider {
 public:
  virtual ~RouteProvider() = default;
  virtual std::string_view name() const = 0;
  virtual RouteResult compute(LatLon from, LatLon to) = 0;
};

// Google's encoded polyline format, used by both Google and OSRM.
std::vector<LatLon> decodePolyline(std::string_view encoded, int precision = 5);

// Response parsers, separate from the HTTP calls so they can be tested.
RouteResult parseGoogleRoute(std::string_view json);
RouteResult parseOsrmRoute(std::string_view json);

}  // namespace hud
