// Local time, UTC (Zulu) and date in the top-right corner.
#include <chrono>
#include <ctime>

#include "hud/draw_util.h"
#include "hud/theme.h"
#include "hud/widget.h"

namespace hud {

class ClockWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "clock"; }
  Anchor anchor() const override { return Anchor::TopRight; }
  ImVec2 size(ImVec2) const override { return {370.0f, 186.0f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{}, utc{};
    localtime_r(&now, &local);
    gmtime_r(&now, &utc);

    char localBuf[16], zuluBuf[16], dateBuf[24];
    std::strftime(localBuf, sizeof localBuf, "%H:%M:%S", &local);
    std::strftime(zuluBuf, sizeof zuluBuf, "%H%MZ", &utc);
    std::strftime(dateBuf, sizeof dateBuf, "%d %b %Y", &local);

    dl.AddRectFilled(o, {o.x + sz.x, o.y + sz.y}, theme::kBackdrop, 8.0f);
    const float right = o.x + sz.x - 16.0f;
    auto rightAligned = [&](ImFont* f, float px, float y, ImU32 col, const char* s) {
      dl.AddText(f, px, {right - textSize(f, px, s).x, y}, col, s);
    };
    rightAligned(ctx.fonts.large, theme::kLargeSize, o.y + 8.0f, theme::kPrimary, localBuf);
    rightAligned(ctx.fonts.body, theme::kBodySize, o.y + 86.0f, theme::kPrimary, zuluBuf);
    rightAligned(ctx.fonts.body, theme::kBodySize, o.y + 134.0f, theme::kDim, dateBuf);
  }
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::ClockWidget)
