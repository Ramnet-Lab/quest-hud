#include <doctest/doctest.h>

#include "core/radial.h"

using hud::radialSector;

TEST_CASE("dead zone returns nothing") { CHECK_FALSE(radialSector(0.1f, 0.2f, 5).has_value()); }

TEST_CASE("up is sector 0, sectors run clockwise") {
  CHECK(*radialSector(0, 1, 4) == 0);   // up
  CHECK(*radialSector(1, 0, 4) == 1);   // right
  CHECK(*radialSector(0, -1, 4) == 2);  // down
  CHECK(*radialSector(-1, 0, 4) == 3);  // left
}

TEST_CASE("sector 0 is centred on up, so slightly left of up is still 0") {
  CHECK(*radialSector(-0.3f, 0.95f, 5) == 0);
  CHECK(*radialSector(0.3f, 0.95f, 5) == 0);
}
