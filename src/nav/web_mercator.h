#pragma once

namespace hud {

struct LatLon {
  double lat = 0;  // degrees
  double lon = 0;
};

// Great-circle distance in metres (haversine).
double distanceMetres(LatLon a, LatLon b);
// Initial true bearing from a to b, degrees clockwise from north, 0..360.
double bearingDeg(LatLon a, LatLon b);

// Web Mercator (EPSG:3857), the projection used by slippy-map tiles.
// "World pixels" are pixels of the whole map at a zoom level with 256 px
// tiles: x grows east, y grows south, (0,0) is the north-west corner.
namespace mercator {

inline constexpr int kTileSize = 256;
inline constexpr int kMaxZoom = 19;
inline constexpr double kEarthRadius = 6378137.0;  // metres, WGS84 equatorial

struct Point {
  double x = 0;
  double y = 0;
};

Point project(LatLon p, int zoom);
LatLon unproject(Point p, int zoom);

// Ground metres covered by one world pixel at this latitude and zoom.
double metresPerPixel(double lat, int zoom);

// Moves a point by metres east and north (flat-earth, fine for short hops).
LatLon offsetMetres(LatLon p, double east, double north);

}  // namespace mercator
}  // namespace hud
