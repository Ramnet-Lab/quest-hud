#include "hud/app_selector.h"

#include <cmath>
#include <string>

#include "core/math.h"
#include "core/radial.h"
#include "hud/draw_util.h"
#include "hud/theme.h"

namespace hud {

void AppSelector::handle(const InputEvents& in, AppHost& host, bool moving) {
  if (!open_) return;
  const int count = static_cast<int>(host.apps().size());
  if (auto s = radialSector(in.stickX, in.stickY, count)) highlighted_ = s;

  if (in.back) {
    open_ = false;
    return;
  }
  if (!highlighted_ || !(in.select || in.confirm)) return;

  const auto& app = host.apps()[*highlighted_];
  host.open(app->id(), in.confirm ? Placement::Main : Placement::Pip, moving);
  open_ = false;
}

void AppSelector::draw(ImDrawList& dl, ImVec2 canvas, const AppHost& host,
                       const HudContext& ctx) const {
  if (!open_) return;
  const ImVec2 c(canvas.x / 2, canvas.y / 2 + 20);
  constexpr float kOuter = 300.0f, kInner = 110.0f;
  const int count = static_cast<int>(host.apps().size());
  if (count == 0) return;
  const float step = 2 * kPi / static_cast<float>(count);

  dl.AddCircleFilled(c, kOuter, IM_COL32(0, 14, 10, 190), 96);
  for (int i = 0; i < count; ++i) {
    // Sector i is centred on angle i*step, measured clockwise from up.
    const float mid = static_cast<float>(i) * step;
    const float a0 = mid - step / 2 - kPi / 2, a1 = mid + step / 2 - kPi / 2;
    if (highlighted_ == i) {
      dl.PathArcTo(c, kOuter - 4, a0, a1, 32);
      dl.PathArcTo(c, kInner, a1, a0, 16);
      dl.PathFillConvex(IM_COL32(90, 255, 180, 70));
    }
    dl.AddLine({c.x + std::cos(a0) * kInner, c.y + std::sin(a0) * kInner},
               {c.x + std::cos(a0) * kOuter, c.y + std::sin(a0) * kOuter}, theme::kDim,
               theme::kLine);

    const auto& app = host.apps()[i];
    const std::string label(app->title());
    const float r = (kOuter + kInner) / 2;
    const ImVec2 pos(c.x + std::sin(mid) * r, c.y - std::cos(mid) * r);
    const Placement p = host.placementOf(app.get());
    textCentered(dl, ctx.fonts.body, theme::kBodySize, pos,
                 highlighted_ == i ? theme::kPrimary : theme::kDim, label.c_str());
    if (p != Placement::Hidden)
      textCentered(dl, ctx.fonts.body, theme::kBodySize * 0.8f, {pos.x, pos.y + 30},
                   theme::kDim, placementName(p));
  }
  dl.AddCircle(c, kOuter, theme::kPrimary, 96, theme::kLine);
  dl.AddCircle(c, kInner, theme::kPrimary, 64, theme::kLine);
  textCentered(dl, ctx.fonts.body, theme::kBodySize, c, theme::kPrimary, "APPS");

  const char* hint = ctx.safety.moving ? "TRIG: PIP   A: MAIN (LOCKED)   B: CANCEL"
                                       : "TRIG: PIP   A: MAIN   B: CANCEL";
  textCentered(dl, ctx.fonts.body, theme::kBodySize, {c.x, c.y + kOuter + 30},
               ctx.safety.moving ? theme::kWarn : theme::kDim, hint);
}

}  // namespace hud
