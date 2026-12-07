#include <doctest/doctest.h>

#include <cmath>

#include "drone/drone_camera.h"
#include "drone/drone_commands.h"
#include "drone/drone_link.h"
#include "drone/drone_spotter.h"
#include "tak/cot.h"

using namespace hud;

namespace {

DroneTelemetry hovering(double alt, double yaw, double pitch) {
  DroneTelemetry t;
  t.pos = {38.8895, -77.0352};
  t.alt = alt;
  t.gimbalYaw = yaw;
  t.gimbalPitch = pitch;
  t.hfov = 80;
  t.vfov = 50;
  return t;
}

}  // namespace

TEST_CASE("drone telemetry parses the bridge JSON") {
  auto t = parseDroneTelemetry(R"({"t":"tel","name":"Mini 3","lat":38.9,"lon":-77.0,"alt":60.5,"hdg":90,)"
                               R"("gp":-30,"gy":95,"bat":71,"sats":12,"fly":true,"home":[38.89,-77.01]})");
  REQUIRE(t);
  CHECK(t->name == "Mini 3");
  CHECK(t->alt == doctest::Approx(60.5));
  CHECK(t->gimbalPitch == doctest::Approx(-30));
  CHECK(t->gimbalYaw == doctest::Approx(95));
  CHECK(t->battery == 71);
  CHECK(t->flying);
  REQUIRE(t->home);
  CHECK(t->home->lon == doctest::Approx(-77.01));

  CHECK_FALSE(parseDroneTelemetry(R"({"t":"tel","lat":"x","lon":0})"));
  CHECK_FALSE(parseDroneTelemetry(R"({"seq":1,"pts":[]})"));  // a radar frame
  CHECK_FALSE(parseDroneTelemetry("not json"));
  auto noYaw = parseDroneTelemetry(R"({"t":"tel","lat":1,"lon":2,"hdg":45})");
  REQUIRE(noYaw);
  CHECK(noYaw->gimbalYaw == doctest::Approx(45));  // gimbal follows the aircraft by default
}

TEST_CASE("drone camera centre projects to the ground") {
  // Straight down: directly below the drone.
  auto down = droneGroundPoint(hovering(100, 0, -90));
  REQUIRE(down);
  CHECK(distanceMetres(down->pos, hovering(100, 0, -90).pos) < 0.5);
  CHECK(down->range == doctest::Approx(100).epsilon(0.001));

  // 45 degrees down, looking east: 100 m east, slant 141 m.
  auto east = droneGroundPoint(hovering(100, 90, -45));
  REQUIRE(east);
  CHECK(distanceMetres(hovering(100, 90, -45).pos, east->pos) == doctest::Approx(100).epsilon(0.01));
  CHECK(east->bearing == doctest::Approx(90).epsilon(0.001));
  CHECK(east->range == doctest::Approx(141.42).epsilon(0.01));

  // Lower in the image is closer; right in the image is clockwise.
  auto low = droneGroundPoint(hovering(100, 0, -30), 0, 0.5);
  auto mid = droneGroundPoint(hovering(100, 0, -30));
  auto right = droneGroundPoint(hovering(100, 0, -30), 0.5, 0);
  REQUIRE((low && mid && right));
  CHECK(low->range < mid->range);
  CHECK(right->bearing > 0);
  CHECK(right->bearing < 90);

  // Level camera sees the horizon: no ground hit. On the ground: none either.
  CHECK_FALSE(droneGroundPoint(hovering(100, 0, 0)));
  CHECK_FALSE(droneGroundPoint(hovering(0, 0, -90)));
  // Upper image edge above the horizon at a shallow pitch.
  CHECK_FALSE(droneGroundPoint(hovering(100, 0, -10), 0, -1));
}

TEST_CASE("drone footprint is a quadrilateral around the look point") {
  const auto t = hovering(80, 0, -90);
  const auto fp = droneFootprint(t);
  // Looking straight down with yaw north: top-left is north-west of the drone.
  CHECK(fp[0].lat > t.pos.lat);
  CHECK(fp[0].lon < t.pos.lon);
  CHECK(fp[2].lat < t.pos.lat);
  CHECK(fp[2].lon > t.pos.lon);
  // Half width = 80 * tan(40 deg) = 67 m.
  CHECK(distanceMetres(fp[0], fp[1]) == doctest::Approx(2 * 80 * std::tan(40 * 3.14159265 / 180)).epsilon(0.01));

  // A corner above the horizon is clamped to the maximum range.
  const auto shallow = droneFootprint(hovering(50, 0, -5));
  CHECK(distanceMetres(t.pos, shallow[0]) == doctest::Approx(kDroneMaxGroundRange).epsilon(0.05));
}

TEST_CASE("drone spotter tags the crosshair on the ground") {
  DroneLink link(0);
  SpotStore store("HUD-test");
  DroneSpotter drone(link, store);

  drone.update();
  CHECK(drone.place(Affiliation::Hostile).rfind("error", 0) == 0);  // no telemetry yet

  link.receive(R"({"t":"tel","name":"Mini 3","lat":38.8895,"lon":-77.0352,"alt":100,"gy":90,"gp":-45})");
  drone.update();
  REQUIRE(drone.live());
  const std::string reply = drone.place(Affiliation::Hostile);
  CHECK(reply.rfind("S1 hostile", 0) == 0);
  REQUIRE(store.all().size() == 1);
  const Spot& s = store.all()[0];
  CHECK(s.method == SpotMethod::Drone);
  CHECK(s.source == "Mini 3");
  CHECK(distanceMetres({38.8895, -77.0352}, s.pos) == doctest::Approx(100).epsilon(0.01));

  // Crosshair up past the horizon: refused, nothing added.
  link.receive(R"({"t":"tel","lat":38.8895,"lon":-77.0352,"alt":100,"gy":90,"gp":-10})");
  drone.update();
  drone.setCrosshair(0, -1);
  CHECK(drone.place(Affiliation::Hostile).rfind("error", 0) == 0);
  CHECK(store.all().size() == 1);

  // Stick moves the crosshair, A re-centres, trigger spots.
  InputEvents in;
  in.leftY = 1;  // up
  drone.setCrosshair(0, 0);
  CHECK(drone.handleInput(in, 0.5f, Affiliation::Hostile));
  CHECK(drone.v() < 0);
  in = {};
  in.confirm = true;
  drone.handleInput(in, 0.1f, Affiliation::Hostile);
  CHECK(drone.v() == 0);

  Command c;
  c.verb = "drone";
  c.args = {"spot", "0", "0.5"};
  CHECK(droneCommand(c, drone, Affiliation::Unknown).rfind("S2 unknown", 0) == 0);
  c.args = {"status"};
  CHECK(droneCommand(c, drone, Affiliation::Unknown).find("live") != std::string::npos);
}

TEST_CASE("drone is reported over CoT with its sensor field of view") {
  auto t = hovering(60, 120, -30);
  t.name = "Mini 3";
  t.heading = 118;
  const std::string xml = cot::encodeDrone({"HUD-1", "JARVIS"}, t, 1700000000, 30);
  CHECK(xml.find(R"(type="a-f-A-M-H-Q")") != std::string::npos);
  CHECK(xml.find(R"(uid="HUD-1.uav")") != std::string::npos);
  CHECK(xml.find(R"(callsign="JARVIS-UAV")") != std::string::npos);
  CHECK(xml.find("<sensor") != std::string::npos);
  CHECK(xml.find(R"(azimuth="120")") != std::string::npos);
  CHECK(xml.find(R"(range="120")") != std::string::npos);  // 60 / sin(30)
  auto ev = cot::decode(xml);
  REQUIRE(ev);
  CHECK(ev->pos.lat == doctest::Approx(38.8895));
}
