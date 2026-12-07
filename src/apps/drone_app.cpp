// Drone view: the drone's live camera with a crosshair, its telemetry, and
// where the crosshair lands on the ground. In the main view the left stick
// moves the crosshair and the trigger spots what is under it (routed by the
// session to DroneSpotter, see hud_application.cpp).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "apps/hud_app.h"
#include "drone/drone_spotter.h"
#include "hud/draw_util.h"
#include "hud/texture_source.h"
#include "hud/theme.h"
#include "nav/mgrs.h"

namespace hud {

class DroneApp final : public HudApp {
 public:
  std::string_view id() const override { return "drone"; }
  std::string_view title() const override { return "DRONE"; }
  int order() const override { return 22; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (!ctx.drone) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kWarn, "NO DRONE LINK");
      return;
    }
    const DroneSpotter& d = *ctx.drone;
    const float bar = 40;  // telemetry line at the top
    const ImVec2 area{o.x, o.y + bar}, areaSize{size.x, size.y - bar * 2};

    // Video, letterboxed to the frame's aspect.
    ImVec2 v0 = area, v1{area.x + areaSize.x, area.y + areaSize.y};
    const DroneLink::Frame f = d.link().frame();
    if (f.image && ctx.textures) {
      const float aspect = static_cast<float>(f.image->width) / std::max(1, f.image->height);
      float w = areaSize.x, h = w / aspect;
      if (h > areaSize.y) {
        h = areaSize.y;
        w = h * aspect;
      }
      v0 = {area.x + (areaSize.x - w) / 2, area.y + (areaSize.y - h) / 2};
      v1 = {v0.x + w, v0.y + h};
      const std::string key = "drone:" + std::to_string(f.seq);
      if (ImTextureID tex = ctx.textures->texture(key, *f.image)) {
        lastKey_ = key;
        dl.AddImage(tex, v0, v1);
      } else if (!lastKey_.empty()) {
        if (ImTextureID old = ctx.textures->texture(lastKey_, *f.image)) dl.AddImage(old, v0, v1);
      }
      if (!d.link().videoLive()) dl.AddText(ctx.fonts.body, 34, {v0.x + 12, v0.y + 10}, theme::kWarn, "VIDEO STALE");
    } else {
      dl.AddRectFilled(v0, v1, IM_COL32(0, 20, 14, 170));
      textCentered(dl, ctx.fonts.body, 40, {(v0.x + v1.x) / 2, (v0.y + v1.y) / 2 - 20}, theme::kWarn, "NO VIDEO");
    }
    dl.AddRect(v0, v1, theme::kDim, 0, 0, 2);

    // Crosshair.
    const ImVec2 c{(v0.x + v1.x) / 2 + static_cast<float>(d.u()) * (v1.x - v0.x) / 2,
                   (v0.y + v1.y) / 2 + static_cast<float>(d.v()) * (v1.y - v0.y) / 2};
    const auto target = d.target();
    const ImU32 col = target ? theme::kPrimary : theme::kWarn;
    const float k = 30;
    dl.AddLine({c.x - k * 1.6f, c.y}, {c.x - k * 0.4f, c.y}, col, 3);
    dl.AddLine({c.x + k * 0.4f, c.y}, {c.x + k * 1.6f, c.y}, col, 3);
    dl.AddLine({c.x, c.y - k * 1.6f}, {c.x, c.y - k * 0.4f}, col, 3);
    dl.AddLine({c.x, c.y + k * 0.4f}, {c.x, c.y + k * 1.6f}, col, 3);

    char buf[200];
    const auto& t = d.telemetry();
    if (!t) {
      std::snprintf(buf, sizeof buf, "NO TELEMETRY  UDP %d", d.link().port());
      dl.AddText(ctx.fonts.body, 30, o, theme::kWarn, buf);
      return;
    }
    std::snprintf(buf, sizeof buf, "%s %s  AGL %.0fm  HDG %03.0f  GMB %.0f  %.1fm/s  BAT %d%%  SAT %d", t->name.c_str(),
                  d.live() ? (t->flying ? "AIR" : "GND") : "STALE", t->alt, t->heading, t->gimbalPitch, t->speed,
                  t->battery, t->satellites);
    dl.AddText(ctx.fonts.body, 30, o, d.live() ? theme::kPrimary : theme::kWarn, buf);

    const float y = o.y + size.y - bar + 6;
    if (target) {
      std::snprintf(buf, sizeof buf, "+ %s  %.0fm  TRIG spot  A centre", toMgrs(target->pos).c_str(), target->range);
    } else {
      std::snprintf(buf, sizeof buf, "+ not on the ground  (tilt the gimbal down)");
    }
    dl.AddText(ctx.fonts.body, 30, {o.x, y}, col, buf);
  }

 private:
  std::string lastKey_;
};

}  // namespace hud

HUD_REGISTER_APP(hud::DroneApp)
