#include <doctest/doctest.h>

#include "nav/route.h"

using namespace hud;

TEST_CASE("polyline decodes Google's reference example") {
  // From Google's "Encoded Polyline Algorithm Format" documentation.
  const auto pts = decodePolyline("_p~iF~ps|U_ulLnnqC_mqNvxq`@");
  REQUIRE(pts.size() == 3);
  CHECK(pts[0].lat == doctest::Approx(38.5));
  CHECK(pts[0].lon == doctest::Approx(-120.2));
  CHECK(pts[1].lat == doctest::Approx(40.7));
  CHECK(pts[1].lon == doctest::Approx(-120.95));
  CHECK(pts[2].lat == doctest::Approx(43.252));
  CHECK(pts[2].lon == doctest::Approx(-126.453));
}

TEST_CASE("Google Routes response parses into steps") {
  const char* json = R"({"routes":[{"distanceMeters":420,"duration":"310s",
    "polyline":{"encodedPolyline":"_p~iF~ps|U_ulLnnqC"},
    "legs":[{"steps":[
      {"distanceMeters":120,"startLocation":{"latLng":{"latitude":38.5,"longitude":-120.2}},
       "navigationInstruction":{"maneuver":"DEPART","instructions":"Head north"}},
      {"distanceMeters":300,"startLocation":{"latLng":{"latitude":38.6,"longitude":-120.3}},
       "navigationInstruction":{"maneuver":"TURN_LEFT","instructions":"Turn left onto Main St"}}]}]}]})";
  const RouteResult r = parseGoogleRoute(json);
  REQUIRE(r.route);
  CHECK(r.route->distance == 420);
  CHECK(r.route->duration == 310);
  CHECK(r.route->path.size() == 2);
  REQUIRE(r.route->steps.size() == 2);
  CHECK(r.route->steps[1].turn == Turn::Left);
  CHECK(r.route->steps[1].text == "Turn left onto Main St");
  CHECK(r.route->steps[1].start.lat == doctest::Approx(38.6));
}

TEST_CASE("Google error responses keep their message") {
  const RouteResult r = parseGoogleRoute(
      R"({"error":{"code":403,"message":"Routes API has not been used in project","status":"PERMISSION_DENIED"}})");
  CHECK_FALSE(r.route);
  CHECK(r.error == "Routes API has not been used in project");
  CHECK_FALSE(parseGoogleRoute("{}").route);
  CHECK_FALSE(parseGoogleRoute("not json").route);
}

TEST_CASE("OSRM response parses, with lon/lat order and generated text") {
  const char* json = R"({"code":"Ok","routes":[{"geometry":"_p~iF~ps|U_ulLnnqC","distance":500,"duration":360,
    "legs":[{"steps":[
      {"distance":200,"name":"High St","maneuver":{"type":"depart","location":[-120.2,38.5]}},
      {"distance":300,"name":"Park Rd","maneuver":{"type":"turn","modifier":"slight right","location":[-120.3,38.6]}},
      {"distance":0,"name":"","maneuver":{"type":"arrive","location":[-120.95,40.7]}}]}]}]})";
  const RouteResult r = parseOsrmRoute(json);
  REQUIRE(r.route);
  REQUIRE(r.route->steps.size() == 3);
  CHECK(r.route->steps[0].start.lat == doctest::Approx(38.5));
  CHECK(r.route->steps[0].start.lon == doctest::Approx(-120.2));
  CHECK(r.route->steps[1].turn == Turn::SlightRight);
  CHECK(r.route->steps[1].text == "Turn slight right onto Park Rd");
  CHECK(r.route->steps[2].turn == Turn::Arrive);
  CHECK_FALSE(parseOsrmRoute(R"({"code":"NoRoute","message":"Impossible route"})").route);
}

TEST_CASE("distance and bearing") {
  CHECK(distanceMetres({0, 0}, {0, 1}) == doctest::Approx(111319.5).epsilon(1e-3));
  CHECK(bearingDeg({0, 0}, {1, 0}) == doctest::Approx(0));
  CHECK(bearingDeg({0, 0}, {0, 1}) == doctest::Approx(90));
  CHECK(bearingDeg({0, 0}, {0, -1}) == doctest::Approx(270));
}
