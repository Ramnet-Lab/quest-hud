#include "tak/team_commands.h"

#include <cstdio>
#include <ctime>

#include "spot/spot_store.h"
#include "tak/tak_mesh.h"

namespace hud {
namespace {

std::string roster(const Team& team, const LatLon* here, std::time_t now) {
  if (team.members().empty()) return "no teammates heard (is TAK on?)";
  std::string out;
  for (const Teammate& m : team.members()) {
    char buf[160];
    const long age = static_cast<long>(now - m.time);
    if (here) {
      std::snprintf(buf, sizeof buf, "%s%s %.0f m @ %03.0f, %lds ago%s", out.empty() ? "" : " | ", m.callsign.c_str(),
                    distanceMetres(*here, m.pos), bearingDeg(*here, m.pos), age, now > m.stale ? " STALE" : "");
    } else {
      std::snprintf(buf, sizeof buf, "%s%s %.5f,%.5f, %lds ago%s", out.empty() ? "" : " | ", m.callsign.c_str(),
                    m.pos.lat, m.pos.lon, age, now > m.stale ? " STALE" : "");
    }
    out += buf;
  }
  return out;
}

}  // namespace

std::string teamCommand(const Command& c, TakMesh& mesh, SpotStore& spots, const LatLon* here) {
  const std::time_t now = std::time(nullptr);
  const std::string verb = c.args.empty() ? "list" : c.args[0];
  if (verb == "list") return roster(mesh.team(), here, now);
  if (verb == "send") {
    if (c.args.size() != 3) return "error: team send <spot> <callsign>";
    const Spot* s = spots.find(c.args[1]);
    if (!s) return "error: no spot " + c.args[1];
    return mesh.handoff(*s, c.args[2], now);
  }
  if (verb == "ack") return mesh.acknowledge(now);
  if (verb == "chat") {
    if (c.args.size() < 3) return "error: team chat <callsign|all> <text>";
    std::string text;
    for (size_t i = 2; i < c.args.size(); ++i) text += (i > 2 ? " " : "") + c.args[i];
    return mesh.chat(c.args[1], text, now);
  }
  if (verb == "log") {
    std::string out;
    for (const auto& h : mesh.team().handoffs()) {
      out += (out.empty() ? "" : " | ") + std::string(h.incoming ? "from " : "to ") + h.peerCallsign + ": " + h.label +
             (h.acked ? " ACK" : " waiting");
    }
    const auto& chat = mesh.team().chat();
    for (size_t i = chat.size() > 5 ? chat.size() - 5 : 0; i < chat.size(); ++i) {
      out += (out.empty() ? "" : " | ") + chat[i].from + "> " + chat[i].text;
    }
    return out.empty() ? "nothing yet" : out;
  }
  return "error: team [list] | send <spot> <callsign> | ack | chat <callsign|all> <text> | log";
}

}  // namespace hud
