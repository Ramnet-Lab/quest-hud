#include <doctest/doctest.h>

#include "nav/web_mercator.h"

using namespace hud;

TEST_CASE("mercator puts lat/lon 0,0 in the middle of the world") {
  const auto p = mercator::project({0, 0}, 0);
  CHECK(p.x == doctest::Approx(128));
  CHECK(p.y == doctest::Approx(128));
}

TEST_CASE("mercator matches a known tile") {
  // Greenwich observatory: tile 16/32767/21801 (OSM wiki formula, worked in Python).
  const auto p = mercator::project({51.4778, -0.0015}, 16);
  CHECK(static_cast<int>(p.x / mercator::kTileSize) == 32767);
  CHECK(static_cast<int>(p.y / mercator::kTileSize) == 21801);
}

TEST_CASE("mercator project and unproject round-trip") {
  const LatLon in{-33.8568, 151.2153};
  const LatLon out = mercator::unproject(mercator::project(in, 17), 17);
  CHECK(out.lat == doctest::Approx(in.lat).epsilon(1e-9));
  CHECK(out.lon == doctest::Approx(in.lon).epsilon(1e-9));
}

TEST_CASE("mercator metres per pixel halves per zoom and shrinks with latitude") {
  CHECK(mercator::metresPerPixel(0, 0) == doctest::Approx(156543.03).epsilon(1e-4));
  CHECK(mercator::metresPerPixel(0, 1) == doctest::Approx(mercator::metresPerPixel(0, 0) / 2));
  CHECK(mercator::metresPerPixel(60, 0) == doctest::Approx(mercator::metresPerPixel(0, 0) / 2));
}

TEST_CASE("offsetMetres moves north and east") {
  const LatLon p = mercator::offsetMetres({0, 0}, 0, 1000);
  CHECK(p.lat == doctest::Approx(0.0089832).epsilon(1e-4));
  CHECK(p.lon == doctest::Approx(0));
  const LatLon q = mercator::offsetMetres({60, 0}, 1000, 0);
  CHECK(q.lon == doctest::Approx(2 * 0.0089832).epsilon(1e-4));  // degrees shrink by cos(lat)
}
