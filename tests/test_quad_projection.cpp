#include <doctest/doctest.h>

#include "hud/quad_projection.h"

using namespace hud;

TEST_CASE("projectToQuad maps straight ahead to the canvas centre") {
  const Pose eye{};
  const Pose quad{{0, 0, -1}, {}};
  const QuadHit h = projectToQuad(eye, {0, 0, -1}, quad, 1.4f, 0.875f, 1600, 1000);
  CHECK(h.front);
  CHECK(h.x == doctest::Approx(800));
  CHECK(h.y == doctest::Approx(500));
}

TEST_CASE("projectToQuad puts right and up where expected") {
  const Pose quad{{0, 0, -1}, {}};
  // 0.35 m right and 0.2 m up at 1 m: a quarter of the width right, up by 0.2/0.875 of the height.
  const QuadHit h = projectToQuad(Pose{}, {0.35f, 0.2f, -1}, quad, 1.4f, 0.875f, 1600, 1000);
  CHECK(h.x == doctest::Approx(1200));
  CHECK(h.y == doctest::Approx(500 - 0.2f / 0.875f * 1000));
}

TEST_CASE("projectToQuad stays on the world direction when the quad is turned") {
  // Quad turned 90 degrees left (now at -X); a target straight ahead (-Z) is off its right edge.
  const Quat left = quatFromYawPitch(degToRad(90), 0);
  const Pose quad{rotate(left, {0, 0, -1}), left};
  const QuadHit h = projectToQuad(Pose{}, {0, 0, -1}, quad, 1.4f, 0.875f, 1600, 1000);
  CHECK(h.x > 1600);
}

TEST_CASE("projectToQuad flags targets behind") {
  const Pose quad{{0, 0, -1}, {}};
  const QuadHit h = projectToQuad(Pose{}, {0.2f, 0, 1}, quad, 1.4f, 0.875f, 1600, 1000);
  CHECK_FALSE(h.front);
  CHECK(h.x > 800);
}
