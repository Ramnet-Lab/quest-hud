// Next turn while navigating: arrow, distance, instruction. Top left, clear
// of the main view.
#include <cstdio>

#include "hud/draw_util.h"
#include "hud/theme.h"
#include "hud/widget.h"
#include "nav/navigator.h"

namespace hud {

class GuidanceWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "guidance"; }
  Anchor anchor() const override { return Anchor::TopLeft; }
  ImVec2 size(ImVec2) const override { return {440.0f, 150.0f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    if (!ctx.nav || ctx.nav->state() == Navigator::State::Idle) return;
    dl.AddRectFilled(o, {o.x + sz.x, o.y + sz.y}, theme::kBackdrop, 8.0f);
    const float pad = 14;
    const Navigator& nav = *ctx.nav;

    if (nav.state() == Navigator::State::Routing) {
      line(dl, ctx, {o.x + pad, o.y + pad}, theme::kDim, "ROUTING...");
      return;
    }
    if (nav.state() == Navigator::State::Failed) {
      line(dl, ctx, {o.x + pad, o.y + pad}, theme::kWarn, ("NO ROUTE: " + nav.message()).c_str());
      return;
    }
    const auto next = nav.next();
    if (!next) {
      line(dl, ctx, {o.x + pad, o.y + pad}, theme::kDim, "WAITING FOR POSITION");
      return;
    }

    const float icon = 96;
    drawTurnArrow(dl, {o.x + pad + icon / 2, o.y + pad + icon / 2}, icon, turnAngle(next->turn),
                  theme::kPrimary);
    const float x = o.x + pad * 2 + icon;
    dl.AddText(ctx.fonts.large, theme::kLargeSize, {x, o.y + pad}, theme::kPrimary,
               distance(next->distance).c_str());
    dl.AddText(ctx.fonts.body, theme::kBodySize, {x, o.y + pad + 64}, theme::kPrimary,
               turnLabel(next->turn));
    dl.PushClipRect(o, {o.x + sz.x - pad, o.y + sz.y}, true);
    dl.AddText(ctx.fonts.body, theme::kBodySize * 0.7f, {o.x + pad, o.y + sz.y - 34}, theme::kDim,
               next->text.c_str());
    dl.PopClipRect();
  }

 private:
  static std::string distance(double m) {
    char buf[32];
    if (m >= 1000) {
      std::snprintf(buf, sizeof buf, "%.1f km", m / 1000);
    } else {
      std::snprintf(buf, sizeof buf, "%.0f m", m < 10 ? m : std::round(m / 10) * 10);
    }
    return buf;
  }

  static void line(ImDrawList& dl, const HudContext& ctx, ImVec2 at, ImU32 col, const char* s) {
    dl.AddText(ctx.fonts.body, theme::kBodySize, at, col, s);
  }
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::GuidanceWidget)
