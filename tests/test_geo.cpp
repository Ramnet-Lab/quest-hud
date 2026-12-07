#include <doctest/doctest.h>

#include "core/geo.h"

using namespace hud;

TEST_CASE("wrap360 maps any angle into [0,360)") {
  CHECK(geo::wrap360(0) == doctest::Approx(0));
  CHECK(geo::wrap360(360) == doctest::Approx(0));
  CHECK(geo::wrap360(-90) == doctest::Approx(270));
  CHECK(geo::wrap360(725) == doctest::Approx(5));
}

TEST_CASE("angleDiff takes the short way round") {
  CHECK(geo::angleDiff(350, 10) == doctest::Approx(20));
  CHECK(geo::angleDiff(10, 350) == doctest::Approx(-20));
  CHECK(geo::angleDiff(0, 180) == doctest::Approx(180));
}

TEST_CASE("headingFromForward is clockwise from -Z") {
  CHECK(geo::headingFromForward({0, 0, -1}) == doctest::Approx(0));
  CHECK(geo::headingFromForward({1, 0, 0}) == doctest::Approx(90));
  CHECK(geo::headingFromForward({0, 0, 1}) == doctest::Approx(180));
  CHECK(geo::headingFromForward({-1, 0, 0}) == doctest::Approx(270));
}

TEST_CASE("yaw/pitch round-trip through a quaternion") {
  const float yaw = degToRad(35), pitch = degToRad(-12);
  const Vec3 f = rotate(quatFromYawPitch(yaw, pitch), {0, 0, -1});
  CHECK(geo::yawFromForward(f) == doctest::Approx(yaw).epsilon(1e-4));
  CHECK(geo::pitchFromForward(f) == doctest::Approx(pitch).epsilon(1e-4));
}
