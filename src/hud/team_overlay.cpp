#include "hud/team_overlay.h"

#include <cmath>
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

#include "hud/draw_util.h"
#include "hud/quad_projection.h"
#include "hud/spot_overlay.h"
#include "hud/theme.h"
#include "nav/geo_frame.h"
#include "spot/spot_store.h"
#include "spot/spotter.h"
#include "tak/team.h"

namespace hud {
namespace {

constexpr ImU32 kHandoff = IM_COL32(255, 220, 60, 250);

std::string distanceText(double m) {
  char buf[24];
  if (m >= 1000) std::snprintf(buf, sizeof buf, "%.1fkm", m / 1000);
  else std::snprintf(buf, sizeof buf, "%.0fm", m);
  return buf;
}

void banner(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, float y, ImU32 col, const char* text) {
  const ImVec2 sz = textSize(ctx.fonts.body, theme::kBodySize, text);
  const ImVec2 o{(canvas.x - sz.x) / 2, y};
  dl.AddRectFilled({o.x - 14, o.y - 8}, {o.x + sz.x + 14, o.y + sz.y + 8}, IM_COL32(0, 0, 0, 190), 8);
  dl.AddRect({o.x - 14, o.y - 8}, {o.x + sz.x + 14, o.y + sz.y + 8}, col, 8, 0, 3);
  dl.AddText(ctx.fonts.body, theme::kBodySize, o, col, text);
}

}  // namespace

void drawTeamInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                    float heightM) {
  if (!ctx.team || !ctx.spotter || !ctx.spotter->geo() || !ctx.spotter->geo()->valid()) return;
  const GeoFrame& geo = *ctx.spotter->geo();
  const std::time_t now = std::time(nullptr);
  auto hitFor = [&](LatLon p) {
    return projectToQuad(geo.head(), geo.directionTo(p), quad, widthM, heightM, canvas.x, canvas.y);
  };

  std::vector<ImVec2> edges;
  for (const Teammate& m : ctx.team->members()) {
    const double d = distanceMetres(geo.origin(), m.pos);
    if (d > 20000) continue;
    const bool stale = m.stale > 0 && now > m.stale;
    drawWorldMarker(dl, canvas, ctx, hitFor(m.pos), Affiliation::Friend, !stale,
                    m.callsign + " " + distanceText(d) + (stale ? " STALE" : ""), edges);
  }

  // A target handed to us: ring it and say so until acknowledged.
  if (const Handoff* h = ctx.team->pendingIncoming(); h && ctx.spots) {
    const Spot* spot = nullptr;
    for (const Spot& s : ctx.spots->all()) {
      if (s.uid == h->spotUid) spot = &s;
    }
    if (spot) {
      const QuadHit hit = hitFor(spot->pos);
      if (hit.front && hit.x > 0 && hit.x < canvas.x && hit.y > 0 && hit.y < canvas.y) {
        const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(ImGui::GetTime()) * 6.0f);
        dl.AddCircle({hit.x, hit.y}, 52 + 14 * pulse, kHandoff, 0, 5);
      }
      const double d = distanceMetres(geo.origin(), spot->pos);
      char buf[160];
      std::snprintf(buf, sizeof buf, "HANDOFF from %s: %s %s %s @ %03.0f   A ack", h->peerCallsign.c_str(),
                    spot->label.c_str(), affiliationName(spot->affiliation), distanceText(d).c_str(),
                    bearingDeg(geo.origin(), spot->pos));
      banner(dl, canvas, ctx, canvas.y * 0.25f, kHandoff, buf);
    }
  }

  // Our own handoffs still waiting, for two minutes.
  for (const Handoff& h : ctx.team->handoffs()) {
    if (h.incoming || h.acked || now - h.time > 120) continue;
    char buf[96];
    std::snprintf(buf, sizeof buf, "%s -> %s  waiting for ACK", h.label.c_str(), h.peerCallsign.c_str());
    banner(dl, canvas, ctx, canvas.y * 0.31f, theme::kWarn, buf);
    break;
  }
}

}  // namespace hud
