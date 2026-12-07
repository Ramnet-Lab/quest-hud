// Team: who else is on the TAK network (callsign, distance, bearing, age),
// handoffs in and out, and recent chat.
#include <algorithm>
#include <cstdio>
#include <ctime>

#include "apps/hud_app.h"
#include "hud/theme.h"
#include "nav/position_source.h"
#include "tak/team.h"

namespace hud {

class TeamApp final : public HudApp {
 public:
  std::string_view id() const override { return "team"; }
  std::string_view title() const override { return "TEAM"; }
  int order() const override { return 17; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (!ctx.team) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kWarn, "NO TAK LINK");
      return;
    }
    const Team& team = *ctx.team;
    const std::time_t now = std::time(nullptr);
    const GeoFix fix = ctx.position ? ctx.position->fix() : GeoFix{};
    const LatLon here{fix.latitude, fix.longitude};
    const float line = 36;
    float y = o.y;
    char buf[200];

    if (team.members().empty()) {
      dl.AddText(ctx.fonts.body, 30, {o.x, y}, theme::kWarn, "NO TEAMMATES HEARD  (tak on)");
      y += line;
    }
    for (const Teammate& m : team.members()) {
      const bool stale = m.stale > 0 && now > m.stale;
      if (fix.valid) {
        std::snprintf(buf, sizeof buf, "%-10s %6.0fm %03.0f  %3lds%s", m.callsign.c_str(), distanceMetres(here, m.pos),
                      bearingDeg(here, m.pos), static_cast<long>(now - m.time), stale ? "  STALE" : "");
      } else {
        std::snprintf(buf, sizeof buf, "%-10s %3lds%s", m.callsign.c_str(), static_cast<long>(now - m.time),
                      stale ? "  STALE" : "");
      }
      dl.AddText(ctx.fonts.body, 30, {o.x, y}, stale ? theme::kDim : theme::kPrimary, buf);
      y += line;
      if (y > o.y + size.y * 0.45f) break;
    }

    y += line * 0.5f;
    for (auto it = team.handoffs().rbegin(); it != team.handoffs().rend() && y < o.y + size.y * 0.65f; ++it) {
      std::snprintf(buf, sizeof buf, "%s %s %s  %s", it->incoming ? "IN " : "OUT", it->label.c_str(),
                    it->incoming ? ("from " + it->peerCallsign).c_str() : ("to " + it->peerCallsign).c_str(),
                    it->acked ? "ACK" : "WAITING");
      dl.AddText(ctx.fonts.body, 30, {o.x, y}, it->acked ? theme::kDim : theme::kWarn, buf);
      y += line;
    }

    // Newest chat at the bottom.
    const auto& chat = team.chat();
    const int rows = std::max(0, static_cast<int>((o.y + size.y - y - line * 0.5f) / line));
    const size_t first = chat.size() > static_cast<size_t>(rows) ? chat.size() - rows : 0;
    float cy = o.y + size.y - line * static_cast<float>(chat.size() - first);
    for (size_t i = first; i < chat.size(); ++i, cy += line) {
      std::snprintf(buf, sizeof buf, "%s> %s", chat[i].from.c_str(), chat[i].text.c_str());
      dl.AddText(ctx.fonts.body, 28, {o.x, cy}, chat[i].outgoing ? theme::kDim : theme::kPrimary, buf);
    }
  }
};

}  // namespace hud

HUD_REGISTER_APP(hud::TeamApp)
