#include "hud/radar_overlay.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <tuple>

#include "hud/draw_util.h"
#include "hud/quad_projection.h"
#include "hud/theme.h"
#include "radar/radar_scene.h"

namespace hud {

namespace {
constexpr ImU32 kStatic = IM_COL32(90, 255, 180, 95);
constexpr ImU32 kMoving = IM_COL32(255, 110, 60, 240);
constexpr ImU32 kTrack = IM_COL32(255, 70, 70, 240);

float distance(Vec3 a, Vec3 b) {
  const Vec3 d = a - b;
  return std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
}
}  // namespace

void drawRadarInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM) {
  if (!ctx.radar || !ctx.radar->enabled || !ctx.headValid) return;
  const RadarScene& scene = *ctx.radar;
  const Pose& eye = ctx.head;
  auto inside = [&](const QuadHit& h) {
    return h.front && h.x > 0 && h.x < canvas.x && h.y > 0 && h.y < canvas.y;
  };

  for (const auto& p : scene.points()) {
    const QuadHit h = projectToQuad(eye, p.world - eye.position, quad, widthM, heightM, canvas.x, canvas.y);
    if (!inside(h)) continue;
    const float d = std::max(distance(p.world, eye.position), 0.5f);
    // Nearer returns draw bigger; static ones stay small so movers stand out.
    const float r = p.moving ? std::clamp(60.0f / d, 5.0f, 16.0f) : std::clamp(25.0f / d, 2.0f, 8.0f);
    dl.AddCircleFilled({h.x, h.y}, r, p.moving ? kMoving : kStatic, 10);
  }

  char buf[48];
  for (const auto& t : scene.tracks()) {
    const QuadHit h = projectToQuad(eye, t.world - eye.position, quad, widthM, heightM, canvas.x, canvas.y);
    if (!inside(h)) continue;
    // Brackets about 0.6 m wide by 1.7 m tall (a person) at the target's range.
    const float pxPerM = canvas.x / widthM * 1.15f / std::max(t.range, 0.5f);
    const float w = std::clamp(0.3f * pxPerM, 14.0f, 160.0f), ht = std::clamp(0.85f * pxPerM, 30.0f, 400.0f);
    const float k = w * 0.5f;
    const ImVec2 a{h.x - w, h.y - ht}, b{h.x + w, h.y + ht};
    for (const auto& [c, dx, dy] : {std::tuple{a, 1.f, 1.f}, std::tuple{ImVec2{b.x, a.y}, -1.f, 1.f},
                                    std::tuple{ImVec2{a.x, b.y}, 1.f, -1.f}, std::tuple{b, -1.f, -1.f}}) {
      dl.AddLine(c, {c.x + dx * k, c.y}, kTrack, 4);
      dl.AddLine(c, {c.x, c.y + dy * k}, kTrack, 4);
    }
    std::snprintf(buf, sizeof buf, "T%d %.1fm %.1fm/s", t.id, t.range, t.speed);
    const ImVec2 s = textSize(ctx.fonts.body, 30, buf);
    dl.AddRectFilled({h.x - s.x / 2 - 5, b.y + 4}, {h.x + s.x / 2 + 5, b.y + s.y + 8}, IM_COL32(0, 0, 0, 150), 4);
    dl.AddText(ctx.fonts.body, 30, {h.x - s.x / 2, b.y + 6}, kTrack, buf);
  }
}

}  // namespace hud
