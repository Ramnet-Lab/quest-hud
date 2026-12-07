#include <doctest/doctest.h>

#include "core/geo.h"
#include "hud/follow_placement.h"

using namespace hud;

namespace {
Pose headAt(float yawDeg) { return {{0, 1.6f, 0}, quatFromYawPitch(degToRad(yawDeg), 0)}; }
float panelHeading(const Pose& p) { return geo::headingFromForward(forward(p)); }
}  // namespace

TEST_CASE("first update snaps the panel in front of the head") {
  FollowPlacement f;
  const Pose p = f.update(headAt(0), 0.016f);
  CHECK(p.position.z == doctest::Approx(-f.config().distance));
  CHECK(p.position.y == doctest::Approx(1.6f));
}

TEST_CASE("small head turns inside the dead zone leave the panel still") {
  FollowPlacement f;
  f.update(headAt(0), 0.016f);
  Pose p{};
  for (int i = 0; i < 200; ++i) p = f.update(headAt(-4), 0.016f);  // 4 deg right
  CHECK(panelHeading(p) == doctest::Approx(0).epsilon(1e-3));
}

TEST_CASE("large head turns are followed with lag, stopping at the dead-zone edge") {
  FollowPlacement f;
  f.update(headAt(0), 0.016f);
  const Pose early = f.update(headAt(-60), 0.016f);  // turn 60 deg right
  CHECK(panelHeading(early) < 10.0f);                // lags behind

  Pose p{};
  for (int i = 0; i < 400; ++i) p = f.update(headAt(-60), 0.016f);
  CHECK(panelHeading(p) == doctest::Approx(60 - f.config().yawDeadZoneDeg).epsilon(0.01));
}
