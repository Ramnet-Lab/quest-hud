#include "radar/radar_frame.h"

#include <nlohmann/json.hpp>

namespace hud {
namespace {

bool numbers(const nlohmann::json& row, size_t n) {
  if (!row.is_array() || row.size() < n) return false;
  for (size_t i = 0; i < n; ++i)
    if (!row[i].is_number()) return false;
  return true;
}

}  // namespace

std::optional<RadarFrame> parseRadarFrame(std::string_view datagram) {
  const auto doc = nlohmann::json::parse(datagram, nullptr, false);
  if (!doc.is_object() || !doc.contains("pts") || !doc["pts"].is_array()) return std::nullopt;
  RadarFrame f;
  if (doc.contains("seq") && doc["seq"].is_number_unsigned()) f.seq = doc["seq"].get<uint32_t>();
  for (const auto& r : doc["pts"]) {
    if (!numbers(r, 3)) continue;  // skip malformed points, keep the frame
    RadarPoint p;
    p.pos = {r[0].get<float>(), r[1].get<float>(), r[2].get<float>()};
    if (r.size() > 3 && r[3].is_number()) p.doppler = r[3].get<float>();
    if (r.size() > 4 && r[4].is_number()) p.snr = r[4].get<float>();
    f.points.push_back(p);
  }
  if (doc.contains("trk") && doc["trk"].is_array()) {
    for (const auto& r : doc["trk"]) {
      if (!numbers(r, 7)) continue;
      f.tracks.push_back({r[0].get<int>(),
                          {r[1].get<float>(), r[2].get<float>(), r[3].get<float>()},
                          {r[4].get<float>(), r[5].get<float>(), r[6].get<float>()}});
    }
  }
  return f;
}

}  // namespace hud
