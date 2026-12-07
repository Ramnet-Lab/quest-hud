#include "hud/drone_overlay.h"

#include <cstdio>

#include "drone/drone_spotter.h"
#include "hud/draw_util.h"
#include "hud/quad_projection.h"
#include "hud/spot_symbol.h"
#include "nav/geo_frame.h"
#include "spot/spotter.h"

namespace hud {
namespace {

constexpr float kEye = 1.6f;  // metres above the ground

bool inside(const QuadHit& h, ImVec2 canvas) {
  return h.front && h.x > 40 && h.x < canvas.x - 40 && h.y > 40 && h.y < canvas.y - 40;
}

}  // namespace

void drawAirSymbol(ImDrawList& dl, ImVec2 c, float size, ImU32 col) {
  const float r = size / 2;
  dl.PathArcTo({c.x, c.y + r * 0.35f}, r, kPi, 2 * kPi, 24);
  dl.PathFillConvex((col & 0x00FFFFFF) | 0x50000000);
  dl.PathArcTo({c.x, c.y + r * 0.35f}, r, kPi, 2 * kPi, 24);
  dl.PathStroke(col, 0, 4);
  dl.AddLine({c.x - r, c.y + r * 0.35f}, {c.x + r, c.y + r * 0.35f}, col, 4);
  // UAV modifier: a small chevron inside the frame.
  dl.AddLine({c.x - r * 0.4f, c.y - r * 0.1f}, {c.x, c.y + r * 0.2f}, col, 3);
  dl.AddLine({c.x, c.y + r * 0.2f}, {c.x + r * 0.4f, c.y - r * 0.1f}, col, 3);
}

void drawDroneInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM) {
  if (!ctx.drone || !ctx.drone->telemetry() || !ctx.spotter || !ctx.spotter->geo()) return;
  const GeoFrame& geo = *ctx.spotter->geo();
  if (!geo.valid()) return;
  const DroneTelemetry& t = *ctx.drone->telemetry();
  const ImU32 col = ctx.drone->live() ? affiliationColour(Affiliation::Friend) : IM_COL32(150, 150, 150, 200);
  const ImVec2 px{canvas.x, canvas.y};

  // Where the camera looks: a ground marker the user can walk or look toward.
  if (const auto aim = ctx.drone->target()) {
    const QuadHit h = projectToQuad(geo.head(), geo.directionTo(aim->pos, kEye), quad, widthM, heightM, px.x, px.y);
    if (inside(h, canvas)) {
      const float k = 22;
      dl.AddCircle({h.x, h.y}, k, col, 0, 3);
      dl.AddLine({h.x - k * 1.6f, h.y}, {h.x - k * 0.5f, h.y}, col, 3);
      dl.AddLine({h.x + k * 0.5f, h.y}, {h.x + k * 1.6f, h.y}, col, 3);
      dl.AddLine({h.x, h.y - k * 1.6f}, {h.x, h.y - k * 0.5f}, col, 3);
      dl.AddLine({h.x, h.y + k * 0.5f}, {h.x, h.y + k * 1.6f}, col, 3);
      dl.AddText(ctx.fonts.body, 26, {h.x + k * 1.2f, h.y + 4}, col, "UAV LOOK");
    }
  }

  // The drone itself, at its height (above take-off, taken as our ground).
  const QuadHit h = projectToQuad(geo.head(), geo.directionTo(t.pos, kEye - static_cast<float>(t.alt)), quad, widthM,
                                  heightM, px.x, px.y);
  if (!inside(h, canvas)) return;
  drawAirSymbol(dl, {h.x, h.y}, 48, col);
  const double d = distanceMetres(geo.origin(), t.pos);
  char buf[64];
  if (d >= 1000) std::snprintf(buf, sizeof buf, "%s %.1fkm %.0fm AGL", t.name.c_str(), d / 1000, t.alt);
  else std::snprintf(buf, sizeof buf, "%s %.0fm %.0fm AGL", t.name.c_str(), d, t.alt);
  const ImVec2 sz = textSize(ctx.fonts.body, 28, buf);
  const ImVec2 p{h.x - sz.x / 2, h.y + 30};
  dl.AddRectFilled({p.x - 5, p.y - 2}, {p.x + sz.x + 5, p.y + sz.y + 2}, IM_COL32(0, 0, 0, 150), 4);
  dl.AddText(ctx.fonts.body, 28, p, col, buf);
}

}  // namespace hud
