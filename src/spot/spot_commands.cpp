#include "spot/spot_commands.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "nav/mgrs.h"
#include "spot/spotter.h"
#include "tak/cot.h"
#include "tak/tak_mesh.h"

namespace hud {
namespace {

bool parseNumber(const std::string& s, double& out) {
  char* end = nullptr;
  out = std::strtod(s.c_str(), &end);
  return !s.empty() && *end == '\0';
}

std::string summary(const Spot& s, const std::optional<GeoFrame>& geo) {
  char buf[200];
  std::string where = s.isLine() ? "line " + std::to_string(static_cast<int>(std::lround(s.bearing))) + " deg"
                                 : formatMgrs(toMgrs(s.pos));
  std::snprintf(buf, sizeof buf, "%s %s %s (%s)", s.label.c_str(), affiliationName(s.affiliation), where.c_str(),
                methodName(s.method));
  std::string out = buf;
  if (geo && geo->valid() && !s.isLine()) {
    std::snprintf(buf, sizeof buf, " %.0f m @ %03.0f", distanceMetres(geo->origin(), s.pos),
                  bearingDeg(geo->origin(), s.pos));
    out += buf;
  }
  return out;
}

}  // namespace

std::string spotCommand(const Command& c, Spotter& spotter, SpotStore& store) {
  if (c.args.empty()) return "error: spot mark|range|place|line|cancel|at|aff|size|activity|unit|equipment|list|info|del";
  const std::string& verb = c.args[0];
  const size_t n = c.args.size();

  if (verb == "mark") {
    if (n == 1) return spotter.mark();
    double r = 0;
    if (!parseNumber(c.args[1], r) || r <= 0) return "error: spot mark [range_m]";
    return spotter.mark(static_cast<float>(r));
  }
  if (verb == "range") {
    double r = 0;
    if (n != 2 || !parseNumber(c.args[1], r)) return "error: spot range <metres>";
    return spotter.setRange(static_cast<float>(r));
  }
  if (verb == "place") return spotter.place();
  if (verb == "auto") return spotter.autoRange();
  if (verb == "aim") {
    if (n != 2 || (c.args[1] != "gaze" && c.args[1] != "hand")) return "error: spot aim gaze|hand";
    spotter.useGaze = c.args[1] == "gaze";
    return spotter.useGaze ? "aiming with the gaze" : "aiming with the controller or hand (gaze when neither)";
  }
  if (verb == "target") {
    if (n != 2) return "error: spot target person|kneeling|head|vehicle|car|truck|door|<metres>";
    return spotter.setTarget(c.args[1]);
  }
  if (verb == "line") return spotter.placeLine();
  if (verb == "cancel") {
    spotter.cancel();
    return "spot cancelled";
  }
  if (verb == "at") {
    double lat = 0, lon = 0;
    if (n != 3 || !parseNumber(c.args[1], lat) || !parseNumber(c.args[2], lon) || std::abs(lat) > 90 ||
        std::abs(lon) > 180) {
      return "error: spot at <lat> <lon>";
    }
    Spot s;
    s.pos = {lat, lon};
    s.method = SpotMethod::Manual;
    s.affiliation = spotter.affiliation;
    return "added " + summary(store.add(std::move(s)), spotter.geo());
  }
  if (verb == "aff") {
    Affiliation a;
    if (n < 2 || !parseAffiliation(c.args[1], a)) return "error: spot aff hostile|friend|neutral|unknown [id]";
    if (n == 2) {
      spotter.affiliation = a;
      return std::string("new spots are ") + affiliationName(a);
    }
    Spot* s = store.find(c.args[2]);
    if (!s || s->remote) return "error: no local spot " + c.args[2];
    Spot copy = *s;
    copy.affiliation = a;
    store.replace(copy);
    return copy.label + " is " + affiliationName(a);
  }
  if (verb == "size" || verb == "activity" || verb == "unit" || verb == "equipment") {
    if (n < 3) return "error: spot " + verb + " <id> <text>";
    Spot* s = store.find(c.args[1]);
    if (!s || s->remote) return "error: no local spot " + c.args[1];
    Spot copy = *s;
    const std::string text = c.rest(2);
    if (verb == "size") copy.salute.size = text;
    else if (verb == "activity") copy.salute.activity = text;
    else if (verb == "unit") copy.salute.unit = text;
    else copy.salute.equipment = text;
    store.replace(copy);
    return copy.label + " " + verb + ": " + text;
  }
  if (verb == "list") {
    if (store.all().empty()) return "no spots";
    std::string out;
    for (const Spot& s : store.all()) out += (out.empty() ? "" : "; ") + summary(s, spotter.geo());
    return out;
  }
  if (verb == "info") {
    Spot* s = n == 2 ? store.find(c.args[1]) : nullptr;
    if (!s) return "error: spot info <id>";
    std::string r = cot::saluteRemarks(*s);
    for (char& ch : r) if (ch == '\n') ch = ' ';
    return summary(*s, spotter.geo()) + " | " + r;
  }
  if (verb == "del") {
    if (n != 2) return "error: spot del <id>|all";
    if (c.args[1] == "all") {
      store.clearLocal();
      return "local spots deleted";
    }
    Spot* s = store.find(c.args[1]);
    if (!s || s->remote) return "error: no local spot " + c.args[1];
    const std::string label = s->label;
    store.remove(s->uid);
    return label + " deleted";
  }
  return "error: spot does not understand " + verb;
}

std::string takCommand(const Command& c, TakMesh& mesh) {
  const std::string verb = c.args.empty() ? "status" : c.args[0];
  const auto& cfg = mesh.config();
  if (verb == "on") {
    std::string error;
    if (!mesh.start(error)) return "error: " + error;
    return "TAK mesh on " + cfg.group + ":" + std::to_string(cfg.port) + " as " + cfg.self.callsign +
           ". Mesh CoT is unencrypted: it broadcasts your position and spots to this network";
  }
  if (verb == "off") {
    mesh.stop();
    return "TAK mesh off";
  }
  if (verb == "callsign") {
    if (c.args.size() != 2) return "error: tak callsign <name>";
    mesh.setCallsign(c.args[1]);
    return "callsign " + c.args[1];
  }
  if (verb == "status") {
    char buf[160];
    std::snprintf(buf, sizeof buf, "TAK mesh %s, %s:%d, callsign %s, uid %s, sent %d, received %d",
                  mesh.running() ? "on" : "off", cfg.group.c_str(), cfg.port, cfg.self.callsign.c_str(),
                  cfg.self.uid.c_str(), mesh.sent(), mesh.received());
    return buf;
  }
  return "error: tak on|off|status|callsign <name>";
}

}  // namespace hud
