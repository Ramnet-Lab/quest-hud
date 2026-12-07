#include "nav/route.h"

#include <cmath>
#include <nlohmann/json.hpp>

namespace hud {

using nlohmann::json;

float turnAngle(Turn t) {
  switch (t) {
    case Turn::SlightLeft: return -40;
    case Turn::Left: return -90;
    case Turn::SharpLeft: return -135;
    case Turn::SlightRight: return 40;
    case Turn::Right: return 90;
    case Turn::SharpRight: return 135;
    case Turn::UTurn: return 180;
    default: return 0;
  }
}

const char* turnLabel(Turn t) {
  switch (t) {
    case Turn::Depart: return "DEPART";
    case Turn::Straight: return "AHEAD";
    case Turn::SlightLeft: return "BEAR LEFT";
    case Turn::Left: return "LEFT";
    case Turn::SharpLeft: return "SHARP LEFT";
    case Turn::SlightRight: return "BEAR RIGHT";
    case Turn::Right: return "RIGHT";
    case Turn::SharpRight: return "SHARP RIGHT";
    case Turn::UTurn: return "U-TURN";
    case Turn::Arrive: return "ARRIVE";
    default: return "CONTINUE";
  }
}

std::vector<LatLon> decodePolyline(std::string_view s, int precision) {
  std::vector<LatLon> out;
  const double factor = std::pow(10.0, precision);
  size_t i = 0;
  long long lat = 0, lon = 0;
  auto next = [&](long long& value) {
    long long result = 0;
    int shift = 0;
    int b;
    do {
      if (i >= s.size()) return false;
      b = s[i++] - 63;
      result |= static_cast<long long>(b & 0x1f) << shift;
      shift += 5;
    } while (b >= 0x20);
    value += (result & 1) ? ~(result >> 1) : (result >> 1);
    return true;
  };
  while (i < s.size()) {
    if (!next(lat) || !next(lon)) break;
    out.push_back({lat / factor, lon / factor});
  }
  return out;
}

namespace {

Turn googleTurn(const std::string& m) {
  if (m == "DEPART") return Turn::Depart;
  if (m == "STRAIGHT" || m == "NAME_CHANGE") return Turn::Straight;
  if (m == "TURN_SLIGHT_LEFT" || m == "FORK_LEFT" || m == "RAMP_LEFT") return Turn::SlightLeft;
  if (m == "TURN_LEFT" || m == "ROUNDABOUT_LEFT") return Turn::Left;
  if (m == "TURN_SHARP_LEFT") return Turn::SharpLeft;
  if (m == "TURN_SLIGHT_RIGHT" || m == "FORK_RIGHT" || m == "RAMP_RIGHT") return Turn::SlightRight;
  if (m == "TURN_RIGHT" || m == "ROUNDABOUT_RIGHT") return Turn::Right;
  if (m == "TURN_SHARP_RIGHT") return Turn::SharpRight;
  if (m == "UTURN_LEFT" || m == "UTURN_RIGHT") return Turn::UTurn;
  return Turn::Other;
}

Turn osrmTurn(const std::string& type, const std::string& mod) {
  if (type == "depart") return Turn::Depart;
  if (type == "arrive") return Turn::Arrive;
  if (mod == "uturn") return Turn::UTurn;
  if (mod == "sharp left") return Turn::SharpLeft;
  if (mod == "left") return Turn::Left;
  if (mod == "slight left") return Turn::SlightLeft;
  if (mod == "sharp right") return Turn::SharpRight;
  if (mod == "right") return Turn::Right;
  if (mod == "slight right") return Turn::SlightRight;
  if (mod == "straight") return Turn::Straight;
  return Turn::Other;
}

// OSRM gives a manoeuvre type, modifier and street; make a sentence of it.
std::string osrmText(const std::string& type, const std::string& mod, const std::string& street) {
  std::string verb;
  if (type == "depart") verb = "Head out";
  else if (type == "arrive") return "Arrive at destination";
  else if (mod.empty() || mod == "straight") verb = "Continue";
  else if (mod == "uturn") verb = "Make a U-turn";
  else verb = "Turn " + mod;
  return street.empty() ? verb : verb + " onto " + street;
}

LatLon googleLatLng(const json& loc) {
  const json& ll = loc.at("latLng");
  return {ll.value("latitude", 0.0), ll.value("longitude", 0.0)};
}

}  // namespace

RouteResult parseGoogleRoute(std::string_view text) {
  const json doc = json::parse(text, nullptr, false);
  if (doc.is_discarded()) return {std::nullopt, "unreadable response"};
  if (doc.contains("error")) {
    return {std::nullopt, doc["error"].value("message", std::string("routing error"))};
  }
  if (!doc.contains("routes") || doc["routes"].empty()) return {std::nullopt, "no route found"};
  try {
    const json& r = doc["routes"][0];
    Route route;
    route.distance = r.value("distanceMeters", 0.0);
    route.duration = std::atof(r.value("duration", std::string("0s")).c_str());  // "165s"
    route.path = decodePolyline(r.at("polyline").at("encodedPolyline").get<std::string>());
    for (const json& leg : r.value("legs", json::array())) {
      for (const json& s : leg.value("steps", json::array())) {
        RouteStep step;
        step.start = googleLatLng(s.at("startLocation"));
        step.distance = s.value("distanceMeters", 0.0);
        if (s.contains("navigationInstruction")) {
          const json& ni = s["navigationInstruction"];
          step.turn = googleTurn(ni.value("maneuver", std::string()));
          step.text = ni.value("instructions", std::string());
        }
        route.steps.push_back(std::move(step));
      }
    }
    if (route.path.empty()) return {std::nullopt, "route has no geometry"};
    return {std::move(route), {}};
  } catch (const json::exception& e) {
    return {std::nullopt, std::string("bad route response: ") + e.what()};
  }
}

RouteResult parseOsrmRoute(std::string_view text) {
  const json doc = json::parse(text, nullptr, false);
  if (doc.is_discarded()) return {std::nullopt, "unreadable response"};
  if (doc.value("code", std::string()) != "Ok" || doc.value("routes", json::array()).empty()) {
    return {std::nullopt, doc.value("message", std::string("no route found"))};
  }
  try {
    const json& r = doc["routes"][0];
    Route route;
    route.distance = r.value("distance", 0.0);
    route.duration = r.value("duration", 0.0);
    route.path = decodePolyline(r.at("geometry").get<std::string>());
    for (const json& leg : r.value("legs", json::array())) {
      for (const json& s : leg.value("steps", json::array())) {
        const json& m = s.at("maneuver");
        const std::string type = m.value("type", std::string());
        const std::string mod = m.value("modifier", std::string());
        RouteStep step;
        step.start = {m.at("location")[1].get<double>(), m.at("location")[0].get<double>()};
        step.turn = osrmTurn(type, mod);
        step.text = osrmText(type, mod, s.value("name", std::string()));
        step.distance = s.value("distance", 0.0);
        route.steps.push_back(std::move(step));
      }
    }
    if (route.path.empty()) return {std::nullopt, "route has no geometry"};
    return {std::move(route), {}};
  } catch (const json::exception& e) {
    return {std::nullopt, std::string("bad route response: ") + e.what()};
  }
}

}  // namespace hud
