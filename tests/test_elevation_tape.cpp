#include <doctest/doctest.h>

#include "hud/elevation_tape.h"

using namespace hud;

TEST_CASE("elevation tape centres the current pitch and puts up at the top") {
  const ElevationTape tape(40, 400);
  CHECK(*tape.yFor(10, 10) == doctest::Approx(200));
  CHECK(*tape.yFor(20, 10) == doctest::Approx(100));  // 10 degrees up: above centre
  CHECK(*tape.yFor(0, 10) == doctest::Approx(300));
  CHECK_FALSE(tape.yFor(40, 10));
}

TEST_CASE("elevation tape ticks every 5 degrees, labels every 10, stops at the poles") {
  const ElevationTape tape(40, 400);
  const auto ticks = tape.ticks(0);
  REQUIRE(ticks.size() == 9);  // -20..+20
  CHECK(ticks.front().label == "-20");
  CHECK(ticks[4].label == "0");
  CHECK(ticks[1].label.empty());
  for (const auto& t : tape.ticks(85)) CHECK(t.elevationDeg <= 90);
  CHECK(ElevationTape::labelFor(30) == "+30");
}
