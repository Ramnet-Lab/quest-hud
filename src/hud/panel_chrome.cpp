#include "hud/panel_chrome.h"

#include "hud/draw_util.h"
#include "hud/theme.h"

namespace hud {

ContentRect drawPanelChrome(ImDrawList& dl, ImVec2 size, const char* title, const char* tag,
                            const HudContext& ctx) {
  constexpr float kBar = 58.0f;
  constexpr float kPad = 16.0f;
  const ImVec2 max(size.x - 2, size.y - 2);

  dl.AddRectFilled({2, 2}, max, IM_COL32(0, 14, 10, 170), 10.0f);
  dl.AddRect({2, 2}, max, theme::kPrimary, 10.0f, 0, theme::kLine);
  dl.AddLine({2, kBar}, {max.x, kBar}, theme::kDim, theme::kLine);
  dl.AddText(ctx.fonts.body, theme::kBodySize, {kPad, 10}, theme::kPrimary, title);
  const float tagW = textSize(ctx.fonts.body, theme::kBodySize, tag).x;
  dl.AddText(ctx.fonts.body, theme::kBodySize, {max.x - kPad - tagW, 10}, theme::kDim, tag);

  return {{kPad, kBar + kPad}, {size.x - 2 * kPad, size.y - kBar - 2 * kPad}};
}

}  // namespace hud
