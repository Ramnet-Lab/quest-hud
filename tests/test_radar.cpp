#include <doctest/doctest.h>

#include "radar/radar_frame.h"
#include "radar/radar_scene.h"
#include "radar/radar_source.h"

using namespace hud;

TEST_CASE("parseRadarFrame reads points and tracks, skipping bad rows") {
  const auto f = parseRadarFrame(
      R"({"seq":7,"pts":[[1,5,0.2,-0.5,12],[0,3,0],["x",1,2]],"trk":[[3,0.5,4,0,0.1,-1,0],[1,2]]})");
  REQUIRE(f);
  CHECK(f->seq == 7);
  REQUIRE(f->points.size() == 2);
  CHECK(f->points[0].pos.y == doctest::Approx(5));
  CHECK(f->points[0].doppler == doctest::Approx(-0.5));
  CHECK(f->points[1].snr == doctest::Approx(0));
  REQUIRE(f->tracks.size() == 1);
  CHECK(f->tracks[0].id == 3);
  CHECK(f->tracks[0].vel.y == doctest::Approx(-1));
  CHECK_FALSE(parseRadarFrame("[]"));
  CHECK_FALSE(parseRadarFrame("not json"));
}

TEST_CASE("RadarSource hands each frame over once") {
  RadarSource src(0);
  CHECK_FALSE(src.live());
  src.receive(R"({"pts":[[0,2,0]]})");
  CHECK(src.live());
  CHECK(src.take());
  CHECK_FALSE(src.take());
}

TEST_CASE("RadarScene puts a boresight return in front of the head") {
  RadarScene scene;
  RadarFrame f;
  f.points.push_back({{0, 5, 0}, 0, 10});
  scene.update(Pose{{0, 1.6f, 0}, {}}, 0.016f, f);
  REQUIRE(scene.points().size() == 1);
  const Vec3 w = scene.points()[0].world;
  CHECK(w.x == doctest::Approx(0));
  CHECK(w.y == doctest::Approx(1.6f));
  CHECK(w.z == doctest::Approx(-5));
}

TEST_CASE("RadarScene follows head yaw") {
  RadarScene scene;
  RadarFrame f;
  f.points.push_back({{0, 5, 0}, 0, 10});
  const Pose turned{{}, quatFromYawPitch(degToRad(90), 0)};  // facing -X
  scene.update(turned, 0.016f, f);
  CHECK(scene.points()[0].world.x == doctest::Approx(-5));
}

TEST_CASE("RadarScene removes own motion from Doppler") {
  RadarScene scene;
  const float dt = 0.1f;
  // Walk forward (-Z) at 1.5 m/s for a second so the velocity estimate settles.
  for (int i = 0; i <= 10; ++i) scene.update(Pose{{0, 0, -0.15f * i}, {}}, dt, std::nullopt);
  RadarFrame f;
  f.points.push_back({{0, 5, 0}, -1.5f, 10});  // static wall ahead: closes at walking speed
  f.points.push_back({{0, 5, 0}, -3.0f, 10});  // something coming at us
  scene.update(Pose{{0, 0, -0.15f * 11}, {}}, dt, f);
  REQUIRE(scene.points().size() == 2);
  CHECK(scene.points()[0].motion == doctest::Approx(0).epsilon(0.05));
  CHECK_FALSE(scene.points()[0].moving);
  CHECK(scene.points()[1].moving);
}

TEST_CASE("RadarScene ages out points and drops far returns") {
  RadarScene scene;
  RadarFrame f;
  f.points.push_back({{0, 5, 0}, 0, 10});
  f.points.push_back({{0, 50, 0}, 0, 10});  // beyond 20 m
  scene.update(Pose{}, 0.016f, f);
  CHECK(scene.points().size() == 1);
  scene.update(Pose{}, 0.5f, std::nullopt);
  CHECK(scene.points().empty());
}
