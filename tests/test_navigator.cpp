#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "nav/navigator.h"

using namespace hud;

namespace {

// An L-shaped walk: 200 m north, then 100 m east.
const LatLon kStart{0, 0};
const LatLon kCorner = mercator::offsetMetres(kStart, 0, 200);
const LatLon kEnd = mercator::offsetMetres(kCorner, 100, 0);

class FakeRoutes final : public RouteProvider {
 public:
  std::atomic<int> calls{0};
  bool fail = false;
  std::string_view name() const override { return "FAKE"; }
  RouteResult compute(LatLon, LatLon) override {
    ++calls;
    if (fail) return {std::nullopt, "nope"};
    Route r;
    r.path = {kStart, kCorner, kEnd};
    r.steps = {{kStart, Turn::Depart, "Head north", 200},
               {kCorner, Turn::Right, "Turn right", 100},
               {kEnd, Turn::Arrive, "Arrive", 0}};
    r.distance = 300;
    return {r, {}};
  }
};

GeoFix at(LatLon p) { return {p.lat, p.lon, 5, true}; }

// Feeds the fix until the navigator leaves the Routing state.
void settle(Navigator& nav, LatLon p) {
  for (int i = 0; i < 200 && nav.state() == Navigator::State::Routing; ++i) {
    nav.update(at(p), 0.016f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
}

}  // namespace

TEST_CASE("navigator routes on the next fix and guides to the first turn") {
  auto provider = std::make_unique<FakeRoutes>();
  Navigator nav(std::move(provider));
  CHECK(nav.state() == Navigator::State::Idle);
  nav.navigateTo(kEnd);
  CHECK(nav.state() == Navigator::State::Routing);
  settle(nav, kStart);
  REQUIRE(nav.state() == Navigator::State::Active);

  nav.update(at(kStart), 0.016f);
  auto next = nav.next();
  REQUIRE(next);
  CHECK(next->turn == Turn::Right);
  CHECK(next->distance == doctest::Approx(200).epsilon(0.01));
  CHECK(next->bearing == doctest::Approx(0).epsilon(0.01));
  CHECK(nav.remaining() == doctest::Approx(300).epsilon(0.01));
}

TEST_CASE("navigator advances past a turn and arrives") {
  Navigator nav(std::make_unique<FakeRoutes>());
  nav.navigateTo(kEnd);
  settle(nav, kStart);
  nav.update(at(mercator::offsetMetres(kCorner, 30, 0)), 0.016f);  // past the corner
  auto next = nav.next();
  REQUIRE(next);
  CHECK(next->turn == Turn::Arrive);
  CHECK(next->distance == doctest::Approx(70).epsilon(0.02));
  CHECK(next->bearing == doctest::Approx(90).epsilon(0.01));

  nav.update(at(mercator::offsetMetres(kEnd, -5, 0)), 0.016f);
  CHECK(nav.state() == Navigator::State::Arrived);
}

TEST_CASE("navigator reroutes after being off route for a while") {
  auto provider = std::make_unique<FakeRoutes>();
  FakeRoutes* fake = provider.get();
  Navigator::Config cfg;
  cfg.rerouteGap = 0;
  Navigator nav(std::move(provider), cfg);
  nav.navigateTo(kEnd);
  settle(nav, kStart);
  CHECK(fake->calls == 1);

  const LatLon off = mercator::offsetMetres(kStart, -150, 100);  // 150 m west of the path
  for (int i = 0; i < 10; ++i) nav.update(at(off), 1.0f);  // 10 s off route
  for (int i = 0; i < 200 && fake->calls < 2; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(2));
  CHECK(fake->calls == 2);
  CHECK(nav.state() == Navigator::State::Active);  // old route stays up meanwhile
}

TEST_CASE("navigator reports failure and cancel goes idle") {
  auto provider = std::make_unique<FakeRoutes>();
  provider->fail = true;
  Navigator nav(std::move(provider));
  nav.navigateTo(kEnd);
  settle(nav, kStart);
  CHECK(nav.state() == Navigator::State::Failed);
  CHECK(nav.message() == "nope");
  nav.cancel();
  CHECK(nav.state() == Navigator::State::Idle);
  CHECK_FALSE(nav.next());
}
