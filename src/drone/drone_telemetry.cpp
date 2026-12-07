#include "drone/drone_telemetry.h"

#include <nlohmann/json.hpp>

namespace hud {

std::optional<DroneTelemetry> parseDroneTelemetry(std::string_view text) {
  const auto j = nlohmann::json::parse(text, nullptr, false);
  if (!j.is_object() || j.value("t", "") != "tel") return std::nullopt;
  if (!j.contains("lat") || !j.contains("lon") || !j["lat"].is_number() || !j["lon"].is_number()) return std::nullopt;
  DroneTelemetry t;
  try {
    t.name = j.value("name", t.name);
    t.pos = {j["lat"].get<double>(), j["lon"].get<double>()};
    t.alt = j.value("alt", 0.0);
    t.heading = j.value("hdg", 0.0);
    t.gimbalPitch = j.value("gp", 0.0);
    t.gimbalYaw = j.value("gy", t.heading);
    t.hfov = j.value("hfov", t.hfov);
    t.vfov = j.value("vfov", t.vfov);
    t.speed = j.value("spd", 0.0);
    t.battery = j.value("bat", -1);
    t.satellites = j.value("sats", -1);
    t.flying = j.value("fly", false);
    if (const auto h = j.find("home"); h != j.end() && h->is_array() && h->size() == 2) {
      t.home = LatLon{(*h)[0].get<double>(), (*h)[1].get<double>()};
    }
  } catch (const nlohmann::json::exception&) {
    return std::nullopt;
  }
  if (t.pos.lat < -90 || t.pos.lat > 90 || t.pos.lon < -180 || t.pos.lon > 180) return std::nullopt;
  return t;
}

}  // namespace hud
