#include <doctest/doctest.h>

#include <cmath>

#include "nav/geo_frame.h"
#include "spot/spot_store.h"
#include "spot/spotter.h"
#include "spot/triangulate.h"

using namespace hud;

namespace {
// Head at the origin facing -Z, which the heading source says is true north.
GeoFrame northFrame(LatLon at = {51.5, -0.1}) {
  return GeoFrame(Pose{}, HeadingFix{0, true}, GeoFix{at.lat, at.lon, 5, true});
}

struct FixedRange : RangeFinder {
  std::optional<float> value;
  std::optional<float> range(Vec3, Vec3) override { return value; }
};
}  // namespace

TEST_CASE("GeoFrame maps world directions to true bearings") {
  // Heading source says the head (facing -Z) points east.
  const GeoFrame f(Pose{}, HeadingFix{90, true}, GeoFix{0, 0, 5, true});
  CHECK(f.trueBearing({0, 0, -1}) == doctest::Approx(90));
  CHECK(f.trueBearing({1, 0, 0}) == doctest::Approx(180));
  const Vec3 d = f.worldDirection(90, 0);
  CHECK(d.z == doctest::Approx(-1));
  CHECK(f.trueBearing(f.worldDirection(237, 0.2)) == doctest::Approx(237).epsilon(1e-4));
}

TEST_CASE("GeoFrame projects a ray onto the ground") {
  const GeoFrame f = northFrame({0, 0});
  const LatLon p = f.project({1, 0, 0}, 1000);  // east
  CHECK(distanceMetres({0, 0}, p) == doctest::Approx(1000).epsilon(0.01));
  CHECK(bearingDeg({0, 0}, p) == doctest::Approx(90).epsilon(1e-3));
}

TEST_CASE("intersectBearings finds the crossing point") {
  const LatLon a{51.5, -0.1};
  const LatLon target = mercator::offsetMetres(a, 300, 400);
  const LatLon b = mercator::offsetMetres(a, 200, 0);
  const auto hit = intersectBearings({a, bearingDeg(a, target)}, {b, bearingDeg(b, target)});
  REQUIRE(hit);
  CHECK(distanceMetres(*hit, target) < 1.0);
}

TEST_CASE("intersectBearings rejects short baselines, shallow angles and lines behind") {
  const LatLon a{51.5, -0.1};
  CHECK_FALSE(intersectBearings({a, 0}, {mercator::offsetMetres(a, 5, 0), 350}));      // 5 m apart
  CHECK_FALSE(intersectBearings({a, 0}, {mercator::offsetMetres(a, 100, 0), 355}));    // 5 degree crossing
  CHECK_FALSE(intersectBearings({a, 180}, {mercator::offsetMetres(a, 100, 0), 135}));  // diverge
}

TEST_CASE("SpotStore numbers local spots and queues them to send") {
  SpotStore store("HUD-test");
  const Spot& s = store.add(Spot{});
  CHECK(s.label == "S1");
  CHECK(s.uid == "HUD-test.spot.1");
  CHECK(store.find("s1") != nullptr);
  CHECK(store.find("last")->uid == s.uid);
  auto out = store.takeOutgoing();
  REQUIRE(out.size() == 1);
  CHECK_FALSE(out[0].deleted);
  CHECK(store.remove("HUD-test.spot.1"));
  out = store.takeOutgoing();
  REQUIRE(out.size() == 1);
  CHECK(out[0].deleted);
}

TEST_CASE("SpotStore applies remote spots on tick and drops them when stale") {
  SpotStore store("HUD-test");
  Spot r;
  r.uid = "ANDROID-1";
  r.label = "VIPER";
  r.stale = 1000;
  store.post(r);
  CHECK(store.all().empty());
  store.tick(500);
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].remote);
  CHECK(store.takeOutgoing().empty());  // remote spots are never re-sent
  store.tick(1001);
  CHECK(store.all().empty());
}

TEST_CASE("SpotStore keeps bearing lines local") {
  SpotStore store("HUD-test");
  Spot line;
  line.method = SpotMethod::BearingOnly;
  store.add(line);
  CHECK(store.takeOutgoing().empty());
}

TEST_CASE("Spotter places a spot at once when the range finder has a range") {
  SpotStore store("HUD-test");
  FixedRange depth;
  depth.value = 40;
  Spotter spotter(store, &depth);
  spotter.track(northFrame(), {}, {0, 0, -1});
  spotter.mark();
  CHECK_FALSE(spotter.pending());
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].method == SpotMethod::Depth);
  CHECK(store.all()[0].range == doctest::Approx(40));
  CHECK(bearingDeg({51.5, -0.1}, store.all()[0].pos) == doctest::Approx(0).epsilon(1e-3));
}

TEST_CASE("Spotter dials a range with the stick and places it with the trigger") {
  SpotStore store("HUD-test");
  Spotter spotter(store);
  spotter.track(northFrame(), {}, {1, 0, 0});  // pointing east
  InputEvents press;
  press.select = true;
  CHECK(spotter.handleInput(press, 0.016f));
  REQUIRE(spotter.pending());
  InputEvents dial;
  dial.rightY = 1;
  for (int i = 0; i < 100; ++i) spotter.handleInput(dial, 0.01f);  // one second: doubles
  CHECK(spotter.pending()->range == doctest::Approx(200).epsilon(0.01));
  spotter.handleInput(press, 0.016f);
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].method == SpotMethod::Dialled);
  CHECK(distanceMetres({51.5, -0.1}, store.all()[0].pos) == doctest::Approx(200).epsilon(0.02));
}

TEST_CASE("Spotter triangulates two bearing lines into one spot") {
  SpotStore store("HUD-test");
  Spotter spotter(store);
  const LatLon a{51.5, -0.1};
  const LatLon target = mercator::offsetMetres(a, 0, 300);  // 300 m north of a
  const LatLon b = mercator::offsetMetres(a, 150, 0);

  spotter.track(northFrame(a), {}, {0, 0, -1});  // looking north from a
  spotter.mark();
  spotter.placeLine();
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].isLine());

  const GeoFrame fb = northFrame(b);
  spotter.track(fb, {}, fb.worldDirection(bearingDeg(b, target), 0));
  spotter.mark();
  const std::string reply = spotter.placeLine();
  CHECK(reply.find("triangulated") != std::string::npos);
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].method == SpotMethod::Triangulated);
  CHECK(distanceMetres(store.all()[0].pos, target) < 2.0);
}

TEST_CASE("Spotter needs a fix to mark") {
  SpotStore store("HUD-test");
  Spotter spotter(store);
  CHECK(spotter.mark().rfind("error", 0) == 0);
  spotter.track(GeoFrame(Pose{}, HeadingFix{}, GeoFix{}), {}, {0, 0, -1});
  CHECK(spotter.mark().rfind("error", 0) == 0);
}
