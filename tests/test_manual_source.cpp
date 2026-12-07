#include <doctest/doctest.h>

#include "core/math.h"
#include "nav/manual_source.h"

using namespace hud;

TEST_CASE("manual source adds the north offset to head heading") {
  ManualSource src(90);  // world -Z points east
  CHECK_FALSE(src.fix().valid);

  src.update({{}, quatFromYawPitch(0, 0)}, 0.016f);
  CHECK(src.heading().valid);
  CHECK(src.heading().trueDeg == doctest::Approx(90));

  src.update({{}, quatFromYawPitch(degToRad(-90), 0)}, 0.016f);  // turn right
  CHECK(src.heading().trueDeg == doctest::Approx(180));
}

TEST_CASE("manual source has no fix without a start point") {
  ManualSource src;
  src.update({{3, 0, -4}, quatFromYawPitch(0, 0)}, 0.016f);
  CHECK_FALSE(src.fix().valid);
}

TEST_CASE("manual source walks the start point with the head") {
  ManualSource src(0, LatLon{0, 0});
  src.update({{0, 1.6f, 0}, quatFromYawPitch(0, 0)}, 0.016f);
  REQUIRE(src.fix().valid);
  CHECK(src.fix().latitude == doctest::Approx(0));

  src.update({{0, 1.6f, -1000}, quatFromYawPitch(0, 0)}, 0.016f);  // 1 km along -Z = north
  CHECK(src.fix().latitude == doctest::Approx(0.0089832).epsilon(1e-4));
  CHECK(src.fix().longitude == doctest::Approx(0).epsilon(1e-9));

  ManualSource turned(90, LatLon{0, 0});  // -Z points east
  turned.update({{0, 0, -1000}, quatFromYawPitch(0, 0)}, 0.016f);
  CHECK(turned.fix().longitude == doctest::Approx(0.0089832).epsilon(1e-4));
  CHECK(turned.fix().latitude == doctest::Approx(0).epsilon(1e-9));
}
