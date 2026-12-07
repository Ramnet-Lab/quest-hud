#include "hud/spot_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#include "hud/draw_util.h"
#include "hud/quad_projection.h"
#include "hud/spot_symbol.h"
#include "hud/theme.h"
#include "spot/spot_store.h"
#include "spot/spotter.h"

namespace hud {
namespace {

constexpr double kMaxShown = 20000;  // metres
constexpr float kEdge = 70;          // edge arrows sit this far inside the canvas

std::string shortDistance(double m) {
  char buf[24];
  if (m >= 1000) std::snprintf(buf, sizeof buf, "%.1fkm", m / 1000);
  else std::snprintf(buf, sizeof buf, "%.0fm", m);
  return buf;
}

void labelBelow(ImDrawList& dl, ImFont* font, ImVec2 at, ImU32 col, const std::string& s) {
  const float px = 30;
  const ImVec2 sz = textSize(font, px, s.c_str());
  const ImVec2 p{at.x - sz.x / 2, at.y};
  dl.AddRectFilled({p.x - 5, p.y - 2}, {p.x + sz.x + 5, p.y + sz.y + 2}, IM_COL32(0, 0, 0, 150), 4);
  dl.AddText(font, px, p, col, s.c_str());
}

// Marker in view, or an arrow on the edge pointing toward it. `edges`
// collects edge label positions so labels of nearby arrows stack.
void drawMarker(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const QuadHit& h, Affiliation a,
                bool filled, const std::string& text, std::vector<ImVec2>& edges) {
  const ImU32 col = affiliationColour(a);
  const bool inside = h.front && h.x > kEdge && h.x < canvas.x - kEdge && h.y > kEdge && h.y < canvas.y - kEdge;
  if (inside) {
    drawSpotSymbol(dl, {h.x, h.y}, 54, a, filled);
    labelBelow(dl, ctx.fonts.body, {h.x, h.y + 34}, col, text);
    return;
  }
  // Clamp the direction from the centre onto the inset edge rectangle.
  const ImVec2 c{canvas.x / 2, canvas.y / 2};
  float dx = h.x - c.x, dy = h.y - c.y;
  if (std::abs(dx) < 1e-3f && std::abs(dy) < 1e-3f) dy = 1;
  const float sx = (c.x - kEdge) / std::max(std::abs(dx), 1e-3f);
  const float sy = (c.y - kEdge) / std::max(std::abs(dy), 1e-3f);
  const float s = std::min(sx, sy);
  const ImVec2 p{c.x + dx * s, c.y + dy * s};
  const float len = std::sqrt(dx * dx + dy * dy);
  const ImVec2 f{dx / len, dy / len}, side{-f.y, f.x};
  const float k = 26;
  dl.AddTriangleFilled({p.x + f.x * k, p.y + f.y * k}, {p.x - f.x * k * 0.4f + side.x * k * 0.7f, p.y - f.y * k * 0.4f + side.y * k * 0.7f},
                       {p.x - f.x * k * 0.4f - side.x * k * 0.7f, p.y - f.y * k * 0.4f - side.y * k * 0.7f}, col);
  ImVec2 at{p.x - f.x * 95, p.y - f.y * 50 - 14};
  for (bool moved = true; moved;) {
    moved = false;
    for (const ImVec2& e : edges) {
      if (std::abs(e.x - at.x) < 160 && std::abs(e.y - at.y) < 34) {
        at.y = e.y + 36;
        moved = true;
      }
    }
  }
  edges.push_back(at);
  labelBelow(dl, ctx.fonts.body, at, col, text);
}

}  // namespace

void drawSpotsInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM) {
  if (!ctx.spotter || !ctx.spotter->geo() || !ctx.spotter->geo()->valid()) return;
  const GeoFrame& geo = *ctx.spotter->geo();
  std::vector<ImVec2> edges;
  auto hitFor = [&](Vec3 dir) { return projectToQuad(geo.head(), dir, quad, widthM, heightM, canvas.x, canvas.y); };

  if (ctx.spots) {
    for (const Spot& s : ctx.spots->all()) {
      if (s.isLine()) continue;
      const double d = distanceMetres(geo.origin(), s.pos);
      if (d > kMaxShown) continue;
      drawMarker(dl, canvas, ctx, hitFor(geo.directionTo(s.pos)), s.affiliation, true,
                 s.label + " " + shortDistance(d), edges);
    }
  }

  const auto& p = ctx.spotter->pending();
  if (!p) return;
  const Affiliation a = ctx.spotter->affiliation;
  const double b = p->bearing * 3.14159265358979323846 / 180;
  const LatLon at = mercator::offsetMetres(p->observer, p->range * std::sin(b), p->range * std::cos(b));

  // Stadiametric brackets: as tall as the target would look at this range,
  // centred on the aim. Dial until they touch the target's top and bottom.
  {
    const double bearing = geo.trueBearing(p->dir);
    const double elev = std::asin(std::clamp(p->dir.y, -1.0f, 1.0f));
    const double half = ctx.spotter->bracketAngle() / 2;
    const QuadHit top = hitFor(geo.worldDirection(bearing, elev + half));
    const QuadHit bot = hitFor(geo.worldDirection(bearing, elev - half));
    const bool shown = top.front && bot.front && top.x > kEdge && top.x < canvas.x - kEdge && top.y > kEdge &&
                       bot.y < canvas.y - kEdge;
    if (!shown) {  // off view: an edge arrow toward the pending target instead
      drawMarker(dl, canvas, ctx, hitFor(geo.directionTo(at)), a, false, "? " + shortDistance(p->range), edges);
    } else {
      const ImU32 col = p->autoRanged ? IM_COL32(255, 220, 80, 245) : affiliationColour(a);
      const float hpx = std::abs(bot.y - top.y);
      const float w = std::clamp(hpx * 0.35f, 24.0f, 220.0f);
      const float tick = std::clamp(hpx * 0.12f, 8.0f, 40.0f);
      for (const QuadHit& e : {top, bot}) {
        const float dir = &e == &top ? 1.0f : -1.0f;
        dl.AddLine({e.x - w, e.y}, {e.x + w, e.y}, IM_COL32(0, 0, 0, 200), 6);
        dl.AddLine({e.x - w, e.y}, {e.x + w, e.y}, col, 3);
        dl.AddLine({e.x - w, e.y}, {e.x - w, e.y + dir * tick}, col, 3);
        dl.AddLine({e.x + w, e.y}, {e.x + w, e.y + dir * tick}, col, 3);
      }
      char lbl[64];
      std::snprintf(lbl, sizeof lbl, "%s %.2fm%s", ctx.spotter->targetName().c_str(), ctx.spotter->targetHeight(),
                    p->autoRanged ? " AUTO" : "");
      dl.AddText(ctx.fonts.body, 28, {top.x + w + 10, top.y - 4}, col, lbl);
      labelBelow(dl, ctx.fonts.body, {bot.x, bot.y + 10}, col, "? " + shortDistance(p->range));
    }
  }

  char buf[128];
  std::snprintf(buf, sizeof buf, "SPOT %03.0f  %s%s   TRIG place  A line  B cancel", p->bearing,
                shortDistance(p->range).c_str(), p->autoRanged ? " AUTO" : "");
  const ImVec2 sz = textSize(ctx.fonts.body, theme::kBodySize, buf);
  const ImVec2 o{(canvas.x - sz.x) / 2, canvas.y * 0.72f};
  dl.AddRectFilled({o.x - 14, o.y - 8}, {o.x + sz.x + 14, o.y + sz.y + 8}, IM_COL32(0, 0, 0, 170), 8);
  dl.AddRect({o.x - 14, o.y - 8}, {o.x + sz.x + 14, o.y + sz.y + 8}, affiliationColour(a), 8, 0, 3);
  dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kPrimary, buf);
}

}  // namespace hud
