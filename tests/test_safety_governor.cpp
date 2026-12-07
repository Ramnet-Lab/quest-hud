#include <doctest/doctest.h>

#include "core/safety_governor.h"

using namespace hud;

namespace {
// Walks at `speed` m/s along -Z for `seconds`, starting at z.
float walk(SafetyGovernor& g, float z, float speed, float seconds) {
  constexpr float dt = 1.0f / 72.0f;
  for (float t = 0; t < seconds; t += dt) {
    z -= speed * dt;
    g.update({0, 1.6f, z}, dt);
  }
  return z;
}
}  // namespace

TEST_CASE("standing still is not moving") {
  SafetyGovernor g;
  walk(g, 0, 0, 3);
  CHECK_FALSE(g.moving());
}

TEST_CASE("walking pace trips moving after the hold time") {
  SafetyGovernor g;
  float z = walk(g, 0, 1.2f, 0.25f);
  CHECK_FALSE(g.moving());  // not yet: smoothing + hold
  z = walk(g, z, 1.2f, 1.0f);
  CHECK(g.moving());
}

TEST_CASE("stopping clears moving only after the exit hold") {
  SafetyGovernor g;
  float z = walk(g, 0, 1.2f, 2);
  REQUIRE(g.moving());
  z = walk(g, z, 0, 1.0f);
  CHECK(g.moving());  // still inside exitHold
  walk(g, z, 0, 1.5f);
  CHECK_FALSE(g.moving());
}

TEST_CASE("vertical motion (crouching) does not count") {
  SafetyGovernor g;
  constexpr float dt = 1.0f / 72.0f;
  for (int i = 0; i < 200; ++i) g.update({0, 1.6f - (i % 2) * 0.05f, 0}, dt);
  CHECK_FALSE(g.moving());
}

TEST_CASE("override wins until set back to auto") {
  SafetyGovernor g;
  g.setOverride(true);
  CHECK(g.moving());
  g.setOverride(std::nullopt);
  CHECK_FALSE(g.moving());
}
