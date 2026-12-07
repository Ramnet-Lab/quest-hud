// System readout: session, frame rate, safety, sensors.
#include <cstdio>
#include <string>

#include "apps/app_host.h"
#include "apps/hud_app.h"
#include "hud/theme.h"
#include "nav/position_source.h"

namespace hud {

class SystemApp final : public HudApp {
 public:
  std::string_view id() const override { return "system"; }
  std::string_view title() const override { return "SYSTEM"; }
  int order() const override { return 50; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2, const HudContext& ctx) override {
    char buf[96];
    float y = o.y;
    auto line = [&](ImU32 col, const char* s) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x, y}, col, s);
      y += 48;
    };
    std::snprintf(buf, sizeof buf, "SESSION  %s", ctx.frame.sessionState.c_str());
    line(theme::kPrimary, buf);
    std::snprintf(buf, sizeof buf, "FPS      %.1f", ctx.frame.fps);
    line(theme::kPrimary, buf);
    std::snprintf(buf, sizeof buf, "MOTION   %s %.2f m/s%s", ctx.safety.moving ? "MOVING" : "STILL",
                  ctx.safety.speed, ctx.safety.forced ? " (forced)" : "");
    line(ctx.safety.moving ? theme::kWarn : theme::kPrimary, buf);
    const std::string src = ctx.position ? std::string(ctx.position->name()) : "NONE";
    std::snprintf(buf, sizeof buf, "HEADING  %s", src.c_str());
    line(theme::kPrimary, buf);
    if (ctx.apps) {
      std::snprintf(buf, sizeof buf, "APPS     %zu loaded", ctx.apps->apps().size());
      line(theme::kDim, buf);
    }
  }
};

}  // namespace hud

HUD_REGISTER_APP(hud::SystemApp)
