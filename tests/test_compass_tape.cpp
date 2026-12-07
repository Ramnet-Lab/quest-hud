#include <doctest/doctest.h>

#include "hud/compass_tape.h"

using namespace hud;

TEST_CASE("current heading sits at the tape centre") {
  CompassTape tape(100, 1000);
  CHECK(*tape.xFor(42, 42) == doctest::Approx(500));
  CHECK(*tape.xFor(52, 42) == doctest::Approx(600));
}

TEST_CASE("bearings off the visible span are hidden, across north too") {
  CompassTape tape(100, 1000);
  CHECK_FALSE(tape.xFor(180, 0).has_value());
  CHECK(*tape.xFor(350, 10) == doctest::Approx(300));
}

TEST_CASE("labels: letters every 45, three digits on other majors") {
  CHECK(CompassTape::labelFor(0) == "N");
  CHECK(CompassTape::labelFor(225) == "SW");
  CHECK(CompassTape::labelFor(30) == "030");
}

TEST_CASE("ticks every 5 degrees, majors every 15") {
  CompassTape tape(90, 900);
  const auto ticks = tape.ticks(0);
  CHECK(ticks.size() == 19);  // -45..45 inclusive
  int majors = 0;
  for (const auto& t : ticks) majors += t.major;
  CHECK(majors == 7);
}
