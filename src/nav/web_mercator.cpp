#include "nav/web_mercator.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace hud::mercator {
namespace {

constexpr double kMaxLat = 85.05112878;  // where the square map ends
constexpr double kPi = std::numbers::pi;

double worldSize(int zoom) { return kTileSize * std::ldexp(1.0, zoom); }

}  // namespace

Point project(LatLon p, int zoom) {
  const double lat = std::clamp(p.lat, -kMaxLat, kMaxLat) * kPi / 180.0;
  const double size = worldSize(zoom);
  return {(p.lon + 180.0) / 360.0 * size,
          (1.0 - std::log(std::tan(lat) + 1.0 / std::cos(lat)) / kPi) / 2.0 * size};
}

LatLon unproject(Point p, int zoom) {
  const double size = worldSize(zoom);
  const double n = kPi - 2.0 * kPi * p.y / size;
  return {std::atan(std::sinh(n)) * 180.0 / kPi, p.x / size * 360.0 - 180.0};
}

double metresPerPixel(double lat, int zoom) {
  return std::cos(lat * kPi / 180.0) * 2.0 * kPi * kEarthRadius / worldSize(zoom);
}

LatLon offsetMetres(LatLon p, double east, double north) {
  const double dLat = north / kEarthRadius * 180.0 / kPi;
  const double dLon = east / (kEarthRadius * std::cos(p.lat * kPi / 180.0)) * 180.0 / kPi;
  return {p.lat + dLat, p.lon + dLon};
}

}  // namespace hud::mercator

namespace hud {

double distanceMetres(LatLon a, LatLon b) {
  constexpr double r = std::numbers::pi / 180.0;
  const double dLat = (b.lat - a.lat) * r;
  const double dLon = (b.lon - a.lon) * r;
  const double h = std::sin(dLat / 2) * std::sin(dLat / 2) +
                   std::cos(a.lat * r) * std::cos(b.lat * r) * std::sin(dLon / 2) * std::sin(dLon / 2);
  return 2 * mercator::kEarthRadius * std::asin(std::min(1.0, std::sqrt(h)));
}

double bearingDeg(LatLon a, LatLon b) {
  constexpr double r = std::numbers::pi / 180.0;
  const double dLon = (b.lon - a.lon) * r;
  const double y = std::sin(dLon) * std::cos(b.lat * r);
  const double x = std::cos(a.lat * r) * std::sin(b.lat * r) -
                   std::sin(a.lat * r) * std::cos(b.lat * r) * std::cos(dLon);
  const double deg = std::atan2(y, x) / r;
  return deg < 0 ? deg + 360.0 : deg;
}

}  // namespace hud
