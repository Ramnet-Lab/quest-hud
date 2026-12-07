// Jarvis transcript panel. Placeholder until milestone 4 wires in Claude.
#include "apps/hud_app.h"
#include "hud/theme.h"

namespace hud {

class AssistantApp final : public HudApp {
 public:
  std::string_view id() const override { return "jarvis"; }
  std::string_view title() const override { return "JARVIS"; }
  int order() const override { return 30; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2, const HudContext& ctx) override {
    dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kDim, "Assistant offline");
    dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x, o.y + 48}, theme::kDim,
               "Claude + voice: milestone 4");
  }
};

}  // namespace hud

HUD_REGISTER_APP(hud::AssistantApp)
