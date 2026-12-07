// Elevation tape down the right side: the vertical counterpart of the
// compass. Shows head pitch against a ladder of elevation angles with the
// horizon marked, and the pitch in degrees beside the caret.
#include <cmath>
#include <string>

#include "core/geo.h"
#include "hud/draw_util.h"
#include "hud/elevation_tape.h"
#include "hud/theme.h"
#include "hud/widget.h"

namespace hud {

class ElevationWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "elevation"; }
  Anchor anchor() const override { return Anchor::RightCenter; }
  ImVec2 size(ImVec2 canvas) const override { return {150.0f, canvas.y * 0.45f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    if (!ctx.headValid) return;
    const float pitch = radToDeg(geo::pitchFromForward(forward(ctx.head)));
    const float tapeW = 70.0f;
    const float tapeX = o.x + sz.x - tapeW;  // tape hugs the right edge, readout to its left
    dl.AddRectFilled({tapeX, o.y}, {o.x + sz.x, o.y + sz.y}, theme::kBackdrop, 8.0f);

    const ElevationTape tape(kSpanDeg, sz.y);
    for (const auto& t : tape.ticks(pitch)) {
      const float y = o.y + t.y;
      const bool horizon = t.elevationDeg == 0;
      const float len = t.major ? 26.0f : 14.0f;
      dl.AddLine({tapeX, y}, {tapeX + len, y}, t.major ? theme::kPrimary : theme::kDim,
                 horizon ? theme::kLine * 2 : theme::kLine);
      if (!t.label.empty()) {
        dl.AddText(ctx.fonts.body, 28.0f, {tapeX + 30.0f, y - 15.0f}, horizon ? theme::kPrimary : theme::kDim,
                   t.label.c_str());
      }
    }

    // Caret on the left of the tape at the current pitch, readout beside it.
    const float cy = o.y + sz.y / 2;
    dl.AddTriangleFilled({tapeX - 2, cy}, {tapeX - 16, cy - 12}, {tapeX - 16, cy + 12}, theme::kPrimary);
    const std::string readout = ElevationTape::labelFor(static_cast<int>(std::lround(pitch)));
    const ImVec2 ts = textSize(ctx.fonts.body, theme::kBodySize, readout.c_str());
    dl.AddText(ctx.fonts.body, theme::kBodySize, {tapeX - 22 - ts.x, cy - ts.y / 2}, theme::kPrimary,
               readout.c_str());
  }

 private:
  static constexpr float kSpanDeg = 40.0f;
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::ElevationWidget)
