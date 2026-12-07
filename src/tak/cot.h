#pragma once

#include <ctime>
#include <optional>
#include <vector>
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
// estimated), SALUTE in <remarks>, linked to the reporter. `dests` adds a
// <marti><dest callsign=..></marti> list: a handoff to those users.
std::string encodeSpot(const Spot& s, const Self& self, std::time_t now, int staleSeconds,
                       const std::vector<std::string>& dests = {});
// Own position report (PLI): type "a-f-G-U-C", how "m-g" from GPS.
std::string encodeSelf(const Self& self, const GeoFix& fix, const HeadingFix& heading, std::time_t now,
                       int staleSeconds);
// A drone flown by this user: type "a-f-A-M-H-Q" (friendly rotary-wing
// UAV), uid "<self>.uav", with a <sensor> detail so ATAK draws the camera's
// field of view. Height is above take-off, so hae is left unknown.
std::string encodeDrone(const Self& self, const DroneTelemetry& t, std::time_t now, int staleSeconds);
// The chat room name ATAK uses for everyone.
inline constexpr const char* kAllChat = "All Chat Rooms";
// A GeoChat message ("b-t-f"), the text chat ATAK shows. toUid/toCallsign
// name one user, or are both kAllChat. ackUid, when set, marks this message
// as the acknowledgement of a handed-off spot (in a <__hudack> detail other
// clients ignore).
std::string encodeChat(const Self& self, const std::string& toUid, const std::string& toCallsign,
                       const std::string& text, std::time_t now, const std::string& messageId,
                       const std::string& ackUid = {});
// Tells other clients to drop the event with this uid ("t-x-d-d").
std::string encodeDelete(const std::string& uid, const Self& self, std::time_t now);

struct Event {
  std::string uid, type, how, callsign, remarks;
  LatLon pos;
  double ce = 0;  // circular error, metres
  std::time_t time = 0, stale = 0;
  std::string deleteUid;  // set on "t-x-d-d" events
  std::string linkUid, linkCallsign;  // <link>: the reporter of a spot, the sender of a chat
  std::string group, role;           // <__group>: team colour and role of a TAK user
  std::optional<double> course, speed;
  std::vector<std::string> dests;    // <marti><dest callsign>: who it is addressed to
  struct Chat {
    std::string text, sender, toUid, room;
    std::string ackUid;  // set when this acknowledges a handed-off spot
  };
  std::optional<Chat> chat;  // set on "b-t-f" GeoChat events
};

// True for a TAK user's own position report (a team member), as opposed to
// a marker they placed: friendly ground unit type, or a team <__group>.
bool isTeammate(const Event& e);
std::optional<Event> decode(std::string_view xml);

// A remote spot for an "a-..." (atom) event; nullopt for anything else.
std::optional<Spot> toSpot(const Event& e);

std::string saluteRemarks(const Spot& s);
Salute parseSalute(std::string_view remarks);

std::string formatTime(std::time_t t);                     // 2026-12-07T15:30:00.000Z
std::optional<std::time_t> parseTime(std::string_view s);  // the same, fraction optional

}  // namespace hud::cot
