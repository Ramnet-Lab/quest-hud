// System status block in the bottom-left corner.
#include <cstdio>
#include <string>

#include "hud/theme.h"
#include "hud/widget.h"
#include "nav/position_source.h"

namespace hud {

class StatusWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "status"; }
  Anchor anchor() const override { return Anchor::BottomLeft; }
  ImVec2 size(ImVec2) const override { return {520.0f, 4 * kLineH + 16.0f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    dl.AddRectFilled(o, {o.x + sz.x, o.y + sz.y}, theme::kBackdrop, 8.0f);

    std::string src = ctx.position ? std::string(ctx.position->name()) : "NONE";
    const bool hasFix = ctx.position && ctx.position->fix().valid;

    char bat[24];
    if (ctx.device.batteryPercent) {
      std::snprintf(bat, sizeof bat, "BAT %d%%%s", *ctx.device.batteryPercent,
                    ctx.device.charging ? " +" : "");
    } else {
      std::snprintf(bat, sizeof bat, "BAT --");
    }
    char fps[24];
    std::snprintf(fps, sizeof fps, "FPS %.0f  %s", ctx.frame.fps,
                  ctx.device.network.empty() ? "" : ctx.device.network.c_str());

    float y = o.y + 8.0f;
    auto line = [&](ImU32 col, const std::string& s) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x + 16.0f, y}, col, s.c_str());
      y += kLineH;
    };
    line(hasFix ? theme::kPrimary : theme::kWarn, (hasFix ? "FIX " : "NO FIX ") + src);
    line(theme::kPrimary, bat);
    line(ctx.safety.moving ? theme::kWarn : theme::kPrimary,
         ctx.safety.moving ? "MOVING - CENTRE CLEAR" : "STILL");
    line(theme::kDim, fps);
  }

 private:
  static constexpr float kLineH = 46.0f;
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::StatusWidget)
