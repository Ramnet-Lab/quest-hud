#pragma once

#include <ctime>
#include <optional>
#include <string>
#include <string_view>

#include "nav/position_source.h"
#include "drone/drone_telemetry.h"
#include "spot/spot.h"

namespace hud::cot {

// Cursor-on-Target, the XML event format TAK clients (ATAK, WinTAK, iTAK)
// exchange. Only the parts the HUD uses: points with a type, a callsign and
// remarks, own-position reports, and deletes.

struct Self {
  std::string uid;       // stable per device
  std::string callsign;
};

// A spot as a CoT event: type "a-<affiliation>-G", how "h-e" (human
// estimated), SALUTE in <remarks>, linked to the reporter.
std::string encodeSpot(const Spot& s, const Self& self, std::time_t now, int staleSeconds);
// Own position report (PLI): type "a-f-G-U-C", how "m-g" from GPS.
std::string encodeSelf(const Self& self, const GeoFix& fix, const HeadingFix& heading, std::time_t now,
                       int staleSeconds);
// A drone flown by this user: type "a-f-A-M-H-Q" (friendly rotary-wing
// UAV), uid "<self>.uav", with a <sensor> detail so ATAK draws the camera's
// field of view. Height is above take-off, so hae is left unknown.
std::string encodeDrone(const Self& self, const DroneTelemetry& t, std::time_t now, int staleSeconds);
// Tells other clients to drop the event with this uid ("t-x-d-d").
std::string encodeDelete(const std::string& uid, const Self& self, std::time_t now);

struct Event {
  std::string uid, type, how, callsign, remarks;
  LatLon pos;
  double ce = 0;  // circular error, metres
  std::time_t time = 0, stale = 0;
  std::string deleteUid;  // set on "t-x-d-d" events
};
std::optional<Event> decode(std::string_view xml);

// A remote spot for an "a-..." (atom) event; nullopt for anything else.
std::optional<Spot> toSpot(const Event& e);

std::string saluteRemarks(const Spot& s);
Salute parseSalute(std::string_view remarks);

std::string formatTime(std::time_t t);                     // 2026-12-07T15:30:00.000Z
std::optional<std::time_t> parseTime(std::string_view s);  // the same, fraction optional

}  // namespace hud::cot
