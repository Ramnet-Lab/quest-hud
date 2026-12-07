#include "tak/cot.h"

#include <pugixml.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

#include "nav/mgrs.h"

namespace hud::cot {
namespace {

constexpr double kUnknown = 9999999.0;  // CoT's "no value" for hae, ce, le

char affiliationCode(Affiliation a) {
  switch (a) {
    case Affiliation::Hostile: return 'h';
    case Affiliation::Friend: return 'f';
    case Affiliation::Neutral: return 'n';
    case Affiliation::Unknown: return 'u';
  }
  return 'u';
}

Affiliation affiliationFromCode(char c) {
  switch (c) {
    case 'h': case 'j': case 'k': case 's': return Affiliation::Hostile;  // incl. joker, faker, suspect
    case 'f': case 'a': return Affiliation::Friend;
    case 'n': return Affiliation::Neutral;
    default: return Affiliation::Unknown;
  }
}

pugi::xml_node startEvent(pugi::xml_document& doc, const std::string& uid, const std::string& type,
                          const char* how, std::time_t now, int staleSeconds) {
  auto decl = doc.append_child(pugi::node_declaration);
  decl.append_attribute("version") = "1.0";
  decl.append_attribute("encoding") = "UTF-8";
  decl.append_attribute("standalone") = "yes";
  auto ev = doc.append_child("event");
  ev.append_attribute("version") = "2.0";
  ev.append_attribute("uid") = uid.c_str();
  ev.append_attribute("type") = type.c_str();
  ev.append_attribute("how") = how;
  const std::string t = formatTime(now);
  ev.append_attribute("time") = t.c_str();
  ev.append_attribute("start") = t.c_str();
  ev.append_attribute("stale") = formatTime(now + staleSeconds).c_str();
  return ev;
}

void addPoint(pugi::xml_node ev, LatLon p, double ce) {
  auto pt = ev.append_child("point");
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.7f", p.lat);
  pt.append_attribute("lat") = buf;
  std::snprintf(buf, sizeof buf, "%.7f", p.lon);
  pt.append_attribute("lon") = buf;
  pt.append_attribute("hae") = kUnknown;
  pt.append_attribute("ce") = ce;
  pt.append_attribute("le") = kUnknown;
}

std::string toString(const pugi::xml_document& doc) {
  std::ostringstream out;
  doc.save(out, "", pugi::format_raw);
  return out.str();
}

// Expected position error of a spot by how it was ranged.
double spotError(const Spot& s) {
  switch (s.method) {
    case SpotMethod::Depth: return 2 + s.range * 0.02;
    case SpotMethod::Triangulated: return 10 + s.range * 0.05;
    case SpotMethod::Dialled: return 10 + s.range * 0.25;
    case SpotMethod::Stadiametric: return 5 + s.range * 0.1;
    case SpotMethod::Drone: return 5 + s.range * 0.05;  // GPS + gimbal angle error, flat ground
    default: return 25;
  }
}

}  // namespace

std::string formatTime(std::time_t t) {
  std::tm tm{};
  gmtime_r(&t, &tm);
  char buf[32];
  std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%S.000Z", &tm);
  return buf;
}

std::optional<std::time_t> parseTime(std::string_view s) {
  std::tm tm{};
  int y, mo, d, h, mi, sec;
  if (std::sscanf(std::string(s).c_str(), "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &sec) != 6) {
    return std::nullopt;
  }
  tm.tm_year = y - 1900;
  tm.tm_mon = mo - 1;
  tm.tm_mday = d;
  tm.tm_hour = h;
  tm.tm_min = mi;
  tm.tm_sec = sec;
  return timegm(&tm);
}

std::string saluteRemarks(const Spot& s) {
  auto field = [](const std::string& v) { return v.empty() ? std::string("-") : v; };
  return "SALUTE\nS: " + field(s.salute.size) + "\nA: " + field(s.salute.activity) + "\nL: " +
         formatMgrs(toMgrs(s.pos)) + "\nU: " + field(s.salute.unit) + "\nT: " + toDtg(s.time) +
         "\nE: " + field(s.salute.equipment);
}

Salute parseSalute(std::string_view remarks) {
  Salute out;
  size_t start = 0;
  while (start <= remarks.size()) {
    size_t end = remarks.find('\n', start);
    if (end == std::string_view::npos) end = remarks.size();
    const std::string_view line = remarks.substr(start, end - start);
    if (line.size() >= 3 && line[1] == ':' && line[2] == ' ') {
      std::string v(line.substr(3));
      if (v == "-") v.clear();
      switch (line[0]) {
        case 'S': out.size = v; break;
        case 'A': out.activity = v; break;
        case 'U': out.unit = v; break;
        case 'E': out.equipment = v; break;
        default: break;
      }
    }
    start = end + 1;
  }
  return out;
}

std::string encodeSpot(const Spot& s, const Self& self, std::time_t now, int staleSeconds,
                       const std::vector<std::string>& dests) {
  pugi::xml_document doc;
  const std::string type = std::string("a-") + affiliationCode(s.affiliation) + "-G";
  auto ev = startEvent(doc, s.uid, type, "h-e", now, staleSeconds);
  addPoint(ev, s.pos, spotError(s));
  auto detail = ev.append_child("detail");
  detail.append_child("contact").append_attribute("callsign") = (self.callsign + "." + s.label).c_str();
  detail.append_child("remarks").text() = saluteRemarks(s).c_str();
  auto link = detail.append_child("link");
  link.append_attribute("uid") = self.uid.c_str();
  link.append_attribute("type") = "a-f-G-U-C";
  link.append_attribute("parent_callsign") = self.callsign.c_str();
  if (!dests.empty()) {
    auto marti = detail.append_child("marti");
    for (const auto& d : dests) marti.append_child("dest").append_attribute("callsign") = d.c_str();
  }
  link.append_attribute("relation") = "p-p";
  detail.append_child("archive");
  return toString(doc);
}

std::string encodeSelf(const Self& self, const GeoFix& fix, const HeadingFix& heading, std::time_t now,
                       int staleSeconds) {
  pugi::xml_document doc;
  auto ev = startEvent(doc, self.uid, "a-f-G-U-C", "m-g", now, staleSeconds);
  addPoint(ev, {fix.latitude, fix.longitude}, fix.accuracyMeters > 0 ? fix.accuracyMeters : kUnknown);
  auto detail = ev.append_child("detail");
  detail.append_child("contact").append_attribute("callsign") = self.callsign.c_str();
  auto group = detail.append_child("__group");
  group.append_attribute("name") = "Cyan";
  group.append_attribute("role") = "Team Member";
  if (heading.valid) {
    auto track = detail.append_child("track");
    track.append_attribute("course") = std::round(heading.trueDeg * 10) / 10;
    track.append_attribute("speed") = 0.0;
  }
  return toString(doc);
}

std::string encodeDrone(const Self& self, const DroneTelemetry& t, std::time_t now, int staleSeconds) {
  pugi::xml_document doc;
  auto ev = startEvent(doc, self.uid + ".uav", "a-f-A-M-H-Q", "m-g", now, staleSeconds);
  addPoint(ev, t.pos, 10);
  auto detail = ev.append_child("detail");
  detail.append_child("contact").append_attribute("callsign") = (self.callsign + "-UAV").c_str();
  auto track = detail.append_child("track");
  track.append_attribute("course") = std::round(t.heading * 10) / 10;
  track.append_attribute("speed") = std::round(t.speed * 10) / 10;
  auto sensor = detail.append_child("sensor");
  sensor.append_attribute("azimuth") = std::round(t.gimbalYaw * 10) / 10;
  sensor.append_attribute("elevation") = std::round(t.gimbalPitch * 10) / 10;
  sensor.append_attribute("fov") = std::round(t.hfov * 10) / 10;
  sensor.append_attribute("vfov") = std::round(t.vfov * 10) / 10;
  // Distance to where the camera centre meets the ground, else a nominal range.
  const double range = t.gimbalPitch < -1 ? std::min(t.alt / std::sin(-t.gimbalPitch * 3.14159265358979 / 180), 3000.0) : 500;
  sensor.append_attribute("range") = std::round(range);
  sensor.append_attribute("model") = t.name.c_str();
  char rem[96];
  std::snprintf(rem, sizeof rem, "%.0f m above take-off, battery %d%%", t.alt, t.battery);
  detail.append_child("remarks").text() = rem;
  auto link = detail.append_child("link");
  link.append_attribute("uid") = self.uid.c_str();
  link.append_attribute("type") = "a-f-G-U-C";
  link.append_attribute("parent_callsign") = self.callsign.c_str();
  link.append_attribute("relation") = "p-p";
  return toString(doc);
}

std::string encodeChat(const Self& self, const std::string& toUid, const std::string& toCallsign,
                       const std::string& text, std::time_t now, const std::string& messageId,
                       const std::string& ackUid) {
  pugi::xml_document doc;
  const std::string uid = "GeoChat." + self.uid + "." + toUid + "." + messageId;
  auto ev = startEvent(doc, uid, "b-t-f", "h-g-i-g-o", now, 24 * 3600);
  addPoint(ev, {0, 0}, kUnknown);
  auto detail = ev.append_child("detail");
  auto chat = detail.append_child("__chat");
  chat.append_attribute("parent") = "RootContactGroup";
  chat.append_attribute("groupOwner") = "false";
  chat.append_attribute("messageId") = messageId.c_str();
  chat.append_attribute("chatroom") = toCallsign.c_str();
  chat.append_attribute("id") = toUid.c_str();
  chat.append_attribute("senderCallsign") = self.callsign.c_str();
  auto grp = chat.append_child("chatgrp");
  grp.append_attribute("uid0") = self.uid.c_str();
  grp.append_attribute("uid1") = toUid.c_str();
  grp.append_attribute("id") = toUid.c_str();
  auto link = detail.append_child("link");
  link.append_attribute("uid") = self.uid.c_str();
  link.append_attribute("type") = "a-f-G-U-C";
  link.append_attribute("relation") = "p-p";
  auto remarks = detail.append_child("remarks");
  remarks.append_attribute("source") = ("BAO.F.ATAK." + self.uid).c_str();
  remarks.append_attribute("to") = toUid.c_str();
  remarks.append_attribute("time") = formatTime(now).c_str();
  remarks.text() = text.c_str();
  if (!ackUid.empty()) detail.append_child("__hudack").append_attribute("uid") = ackUid.c_str();
  return toString(doc);
}

std::string encodeDelete(const std::string& uid, const Self& self, std::time_t now) {
  pugi::xml_document doc;
  auto ev = startEvent(doc, self.uid + ".delete." + uid, "t-x-d-d", "h-g-i-g-o", now, 20);
  addPoint(ev, {0, 0}, kUnknown);
  auto detail = ev.append_child("detail");
  auto link = detail.append_child("link");
  link.append_attribute("uid") = uid.c_str();
  link.append_attribute("relation") = "none";
  link.append_attribute("type") = "none";
  detail.append_child("__forcedelete");
  return toString(doc);
}

std::optional<Event> decode(std::string_view xml) {
  pugi::xml_document doc;
  if (!doc.load_buffer(xml.data(), xml.size())) return std::nullopt;
  const auto ev = doc.child("event");
  if (!ev) return std::nullopt;
  Event e;
  e.uid = ev.attribute("uid").as_string();
  e.type = ev.attribute("type").as_string();
  e.how = ev.attribute("how").as_string();
  if (e.uid.empty() || e.type.empty()) return std::nullopt;
  e.time = parseTime(ev.attribute("time").as_string()).value_or(0);
  e.stale = parseTime(ev.attribute("stale").as_string()).value_or(0);
  const auto pt = ev.child("point");
  e.pos = {pt.attribute("lat").as_double(), pt.attribute("lon").as_double()};
  e.ce = pt.attribute("ce").as_double(kUnknown);
  const auto detail = ev.child("detail");
  e.callsign = detail.child("contact").attribute("callsign").as_string();
  e.remarks = detail.child("remarks").text().as_string();
  const auto link = detail.child("link");
  e.linkUid = link.attribute("uid").as_string();
  e.linkCallsign = link.attribute("parent_callsign").as_string();
  if (e.type == "t-x-d-d") e.deleteUid = e.linkUid;
  if (const auto g = detail.child("__group")) {
    e.group = g.attribute("name").as_string();
    e.role = g.attribute("role").as_string();
  }
  if (const auto t = detail.child("track")) {
    if (t.attribute("course")) e.course = t.attribute("course").as_double();
    if (t.attribute("speed")) e.speed = t.attribute("speed").as_double();
  }
  for (const auto d : detail.child("marti").children("dest")) {
    if (const char* cs = d.attribute("callsign").as_string(); *cs) e.dests.emplace_back(cs);
  }
  if (e.type == "b-t-f") {
    const auto c = detail.child("__chat");
    Event::Chat chat;
    chat.text = e.remarks;
    chat.sender = c.attribute("senderCallsign").as_string();
    chat.room = c.attribute("chatroom").as_string();
    chat.toUid = c.attribute("id").as_string();
    chat.ackUid = detail.child("__hudack").attribute("uid").as_string();
    e.chat = std::move(chat);
  }
  return e;
}

bool isTeammate(const Event& e) {
  if (e.type.rfind("a-f-G-U-C", 0) == 0) return true;
  return !e.group.empty() && e.type.rfind("a-", 0) == 0;
}

std::optional<Spot> toSpot(const Event& e) {
  if (e.type.size() < 3 || e.type[0] != 'a' || e.type[1] != '-') return std::nullopt;
  if (std::abs(e.pos.lat) > 90 || std::abs(e.pos.lon) > 180) return std::nullopt;
  Spot s;
  s.uid = e.uid;
  s.label = e.callsign.empty() ? e.uid.substr(0, 8) : e.callsign;
  s.pos = e.pos;
  s.affiliation = affiliationFromCode(e.type[2]);
  s.method = SpotMethod::Remote;
  s.salute = parseSalute(e.remarks);
  s.time = e.time;
  s.stale = e.stale;
  s.remote = true;
  s.source = e.callsign;
  return s;
}

}  // namespace hud::cot
