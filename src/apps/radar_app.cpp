// Radar scope: a top-down view of the radar's field of view (sensor at the
// bottom, forward up) with range rings, returns and tracked targets.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "apps/hud_app.h"
#include "hud/draw_util.h"
#include "hud/theme.h"
#include "radar/radar_scene.h"

namespace hud {

class RadarApp final : public HudApp {
 public:
  std::string_view id() const override { return "radar"; }
  std::string_view title() const override { return "RADAR"; }
  int order() const override { return 25; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (!ctx.radar) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kWarn, "NO RADAR");
      return;
    }
    const RadarScene& s = *ctx.radar;
    const float range = s.range();
    const ImVec2 origin{o.x + size.x / 2, o.y + size.y - 12};
    const float scale = std::min(size.y - 60, size.x / 2 / std::sin(kHalfFov)) / range;  // px per metre
    auto toScreen = [&](Vec3 sensor) { return ImVec2{origin.x + sensor.x * scale, origin.y - sensor.y * scale}; };

    // Field-of-view wedge and range rings.
    const ImVec2 left = toScreen({-std::sin(kHalfFov) * range, std::cos(kHalfFov) * range, 0});
    const ImVec2 right = toScreen({std::sin(kHalfFov) * range, std::cos(kHalfFov) * range, 0});
    dl.AddLine(origin, left, theme::kDim, 2);
    dl.AddLine(origin, right, theme::kDim, 2);
    const float step = range > 30 ? 10 : range > 12 ? 5 : 2;
    char buf[64];
    for (float r = step; r <= range + 0.01f; r += step) {
      dl.PathArcTo(origin, r * scale, -kPi / 2 - kHalfFov, -kPi / 2 + kHalfFov, 32);
      dl.PathStroke(theme::kDim, 0, 2);
      std::snprintf(buf, sizeof buf, "%.0f", r);
      dl.AddText(ctx.fonts.body, 24, {origin.x + 6, origin.y - r * scale - 2}, theme::kDim, buf);
    }

    for (const auto& p : s.points()) {
      dl.AddCircleFilled(toScreen(p.sensor), p.moving ? 7.0f : 4.5f,
                         p.moving ? IM_COL32(255, 110, 60, 240) : IM_COL32(90, 255, 180, 170));
    }
    for (const auto& t : s.tracks()) {
      const ImVec2 at = toScreen(t.sensor);
      const ImVec2 v = toScreen(t.sensor + t.sensorVel);  // where it will be in 1 s
      dl.AddLine(at, v, IM_COL32(255, 70, 70, 240), 3);
      dl.AddRect({at.x - 14, at.y - 14}, {at.x + 14, at.y + 14}, IM_COL32(255, 70, 70, 240), 0, 0, 3);
      std::snprintf(buf, sizeof buf, "T%d", t.id);
      dl.AddText(ctx.fonts.body, 28, {at.x + 18, at.y - 14}, IM_COL32(255, 70, 70, 240), buf);
    }

    std::snprintf(buf, sizeof buf, "%zu PTS  %zu TRK  %s", s.points().size(), s.tracks().size(),
                  s.enabled ? "VIEW ON" : "VIEW OFF");
    dl.AddText(ctx.fonts.body, 30, o, s.points().empty() ? theme::kWarn : theme::kPrimary,
               s.points().empty() && s.tracks().empty() ? "NO RETURNS" : buf);
  }

 private:
  static constexpr float kHalfFov = 60.0f * kPi / 180.0f;  // IWR6843AOP: about 120 degrees
};

}  // namespace hud

HUD_REGISTER_APP(hud::RadarApp)
