#include "nav/mgrs.h"

#include <cmath>
#include <cstdio>

namespace hud {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kA = 6378137.0;
constexpr double kF = 1 / 298.257223563;
constexpr double kK0 = 0.9996;

int zoneFor(double lat, double lon) {
  int zone = static_cast<int>(std::floor((lon + 180) / 6)) + 1;
  if (zone > 60) zone = 60;  // lon == 180
  if (lat >= 56 && lat < 64 && lon >= 3 && lon < 12) zone = 32;  // south-west Norway
  if (lat >= 72 && lat < 84) {                                     // Svalbard
    if (lon >= 0 && lon < 9) zone = 31;
    else if (lon >= 9 && lon < 21) zone = 33;
    else if (lon >= 21 && lon < 33) zone = 35;
    else if (lon >= 33 && lon < 42) zone = 37;
  }
  return zone;
}

char bandFor(double lat) {
  static const char kBands[] = "CDEFGHJKLMNPQRSTUVWX";
  int i = static_cast<int>(std::floor((lat + 80) / 8));
  if (i > 19) i = 19;  // band X runs 72..84
  return kBands[i];
}

}  // namespace

std::optional<Utm> toUtm(LatLon p) {
  if (p.lat < -80 || p.lat > 84 || p.lon < -180 || p.lon > 180) return std::nullopt;
  const int zone = zoneFor(p.lat, p.lon);
  const double lon0 = (zone - 1) * 6 - 180 + 3;

  // Snyder, Map Projections: A Working Manual (USGS 1395), eqs. 8-9..8-10.
  const double e2 = kF * (2 - kF);
  const double e4 = e2 * e2, e6 = e4 * e2;
  const double ep2 = e2 / (1 - e2);
  const double phi = p.lat * kPi / 180;
  const double s = std::sin(phi), c = std::cos(phi), t = std::tan(phi);
  const double n = kA / std::sqrt(1 - e2 * s * s);
  const double tt = t * t;
  const double cc = ep2 * c * c;
  const double a = c * (p.lon - lon0) * kPi / 180;
  const double m = kA * ((1 - e2 / 4 - 3 * e4 / 64 - 5 * e6 / 256) * phi -
                         (3 * e2 / 8 + 3 * e4 / 32 + 45 * e6 / 1024) * std::sin(2 * phi) +
                         (15 * e4 / 256 + 45 * e6 / 1024) * std::sin(4 * phi) -
                         (35 * e6 / 3072) * std::sin(6 * phi));

  const double a2 = a * a, a3 = a2 * a, a4 = a3 * a, a5 = a4 * a, a6 = a5 * a;
  Utm u;
  u.zone = zone;
  u.band = bandFor(p.lat);
  u.easting = kK0 * n * (a + (1 - tt + cc) * a3 / 6 + (5 - 18 * tt + tt * tt + 72 * cc - 58 * ep2) * a5 / 120) +
              500000;
  u.northing = kK0 * (m + n * t * (a2 / 2 + (5 - tt + 9 * cc + 4 * cc * cc) * a4 / 24 +
                                   (61 - 58 * tt + tt * tt + 600 * cc - 330 * ep2) * a6 / 720));
  if (p.lat < 0) u.northing += 10000000;
  return u;
}

std::string toMgrs(LatLon p, int digits) {
  const auto u = toUtm(p);
  if (!u) return {};
  if (digits < 1) digits = 1;
  if (digits > 5) digits = 5;

  // 100 km square letters, WGS84 ("AA") lettering. Columns cycle through three
  // sets by zone; rows cycle through 20 letters, offset by 5 in even zones.
  static const char* kCols[3] = {"STUVWXYZ", "ABCDEFGH", "JKLMNPQR"};
  static const char kRows[] = "ABCDEFGHJKLMNPQRSTUV";
  const int e100 = static_cast<int>(std::floor(u->easting / 100000));
  const int n100 = static_cast<int>(std::floor(u->northing / 100000));
  const char col = kCols[u->zone % 3][(e100 - 1 + 8) % 8];
  const char row = kRows[(n100 + (u->zone % 2 == 0 ? 5 : 0)) % 20];

  const double scale = std::pow(10.0, 5 - digits);
  const long e = static_cast<long>(std::floor(std::fmod(u->easting, 100000) / scale));
  const long n = static_cast<long>(std::floor(std::fmod(u->northing, 100000) / scale));

  char buf[32];
  std::snprintf(buf, sizeof buf, "%02d%c%c%c%0*ld%0*ld", u->zone, u->band, col, row, digits, e, digits, n);
  return buf;
}

std::string formatMgrs(const std::string& g) {
  // zone(2) band(1) square(2) then an even run of digits.
  if (g.size() < 5) return g;
  const std::string digits = g.substr(5);
  const size_t half = digits.size() / 2;
  std::string out = g.substr(0, 3) + " " + g.substr(3, 2);
  if (half > 0) out += " " + digits.substr(0, half) + " " + digits.substr(half);
  return out;
}

std::string toDtg(std::time_t t) {
  static const char* kMonths[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN",
                                  "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
  std::tm tm{};
  gmtime_r(&t, &tm);
  char buf[16];
  std::snprintf(buf, sizeof buf, "%02d%02d%02dZ%s%02d", tm.tm_mday, tm.tm_hour, tm.tm_min, kMonths[tm.tm_mon],
                tm.tm_year % 100);
  return buf;
}

}  // namespace hud
