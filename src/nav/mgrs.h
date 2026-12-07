#pragma once

#include <ctime>
#include <optional>
#include <string>

#include "nav/web_mercator.h"

namespace hud {

// WGS84 Universal Transverse Mercator coordinates.
struct Utm {
  int zone = 0;        // 1..60, after the Norway and Svalbard exceptions
  char band = 0;       // latitude band letter C..X
  double easting = 0;  // metres
  double northing = 0; // metres, with the 10,000 km false northing in the south
};

// Valid for latitudes -80..84; polar regions (UPS) are not supported.
std::optional<Utm> toUtm(LatLon p);

// Military Grid Reference System, e.g. "18SUJ2348606483". digits per axis:
// 5 = 1 m, 4 = 10 m, 3 = 100 m. Empty when outside -80..84.
std::string toMgrs(LatLon p, int digits = 5);
// The same grid with spaces for reading: "18S UJ 23486 06483".
std::string formatMgrs(const std::string& mgrs);

// Date-time group in UTC: "071530ZDEC26".
std::string toDtg(std::time_t t);

}  // namespace hud
