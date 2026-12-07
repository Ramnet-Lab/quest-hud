#include "hud/hud_canvas.h"

#include <algorithm>
#include <map>

#include "core/log.h"
#include "hud/theme.h"

namespace hud {

HudCanvas::HudCanvas() : widgets_(WidgetRegistry::createAll()) {
  std::stable_sort(widgets_.begin(), widgets_.end(),
                   [](const auto& a, const auto& b) { return a->order() < b->order(); });
  for (const auto& w : widgets_) HUD_INFO("widget loaded: %.*s", (int)w->id().size(), w->id().data());
}

void HudCanvas::draw(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx) {
  const float m = theme::kMargin;
  // Widgets sharing an anchor stack away from the edge they are anchored to.
  std::map<Anchor, float> used;

  for (const auto& w : widgets_) {
    const Anchor a = w->anchor();
    const ImVec2 s = w->size(canvas);
    float& offset = used[a];
    const bool top = a == Anchor::TopLeft || a == Anchor::TopCenter || a == Anchor::TopRight;

    float x = m;
    if (a == Anchor::TopCenter || a == Anchor::BottomCenter) x = (canvas.x - s.x) / 2;
    if (a == Anchor::TopRight || a == Anchor::BottomRight || a == Anchor::RightCenter) x = canvas.x - m - s.x;
    float y = top ? m + offset : canvas.y - m - offset - s.y;
    if (a == Anchor::RightCenter) y = (canvas.y - s.y) / 2;  // mid-height, one widget
    offset += s.y + m;

    w->draw(dl, {x, y}, s, ctx);
  }
}

}  // namespace hud
