#pragma once

#include <optional>

#include "nav/web_mercator.h"

namespace hud {

struct BearingLine {
  LatLon from;
  double bearing = 0;  // true degrees
};

struct TriangulateLimits {
  double minBaseline = 10;      // metres between the two observers
  double minCrossing = 20;      // degrees; shallower crossings smear along the lines
  double maxRange = 10000;      // metres from either observer
};

// Where two lines of bearing cross, if they cross in front of both
// observers at a usable angle. Flat-earth: fine for a few kilometres.
std::optional<LatLon> intersectBearings(const BearingLine& a, const BearingLine& b,
                                        const TriangulateLimits& limits = {});

}  // namespace hud
