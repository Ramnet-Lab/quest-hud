// Compass rose tape across the top of the HUD.
#include <cmath>
#include <cstdio>

#include "core/geo.h"
#include "hud/compass_tape.h"
#include "hud/draw_util.h"
#include "drone/drone_spotter.h"
#include "hud/drone_overlay.h"
#include "hud/spot_symbol.h"
#include "hud/theme.h"
#include "hud/widget.h"
#include "nav/navigator.h"
#include "nav/position_source.h"
#include "spot/spot_store.h"
#include "tak/team.h"
#include "spot/spotter.h"

namespace hud {

class CompassWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "compass"; }
  Anchor anchor() const override { return Anchor::TopCenter; }
  ImVec2 size(ImVec2 canvas) const override { return {canvas.x * 0.6f, 190.0f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    const HeadingFix heading = ctx.position ? ctx.position->heading() : HeadingFix{};
    const float tapeH = 96.0f;
    const ImVec2 tapeMax(o.x + sz.x, o.y + tapeH);
    dl.AddRectFilled(o, tapeMax, theme::kBackdrop, 8.0f);

    if (!heading.valid) {
      textCentered(dl, ctx.fonts.body, theme::kBodySize, {o.x + sz.x / 2, o.y + tapeH / 2},
                   theme::kWarn, "NO HEADING");
      return;
    }

    // Ticks and labels.
    const CompassTape tape(kSpanDeg, sz.x);
    for (const auto& t : tape.ticks(heading.trueDeg)) {
      const float x = o.x + t.x;
      const float len = t.major ? 26.0f : 14.0f;
      dl.AddLine({x, tapeMax.y - len}, {x, tapeMax.y}, t.major ? theme::kPrimary : theme::kDim,
                 theme::kLine);
      if (!t.label.empty()) {
        const bool cardinal = t.label.size() <= 2;
        textCentered(dl, ctx.fonts.body, theme::kBodySize, {x, o.y + 34.0f},
                     cardinal ? theme::kPrimary : theme::kDim, t.label.c_str());
      }
    }

    // Spots within range: their symbol on the tape at their bearing.
    if (ctx.spots && ctx.spotter && ctx.spotter->geo() && ctx.spotter->geo()->valid()) {
      const LatLon here = ctx.spotter->geo()->origin();
      for (const Spot& s : ctx.spots->all()) {
        if (s.isLine() || distanceMetres(here, s.pos) > kSpotRange) continue;
        if (const auto x = tape.xFor(static_cast<float>(bearingDeg(here, s.pos)), heading.trueDeg)) {
          drawSpotSymbol(dl, {o.x + *x, o.y + 14}, 22, s.affiliation);
        }
      }
    }

    // Teammates: a small friendly symbol on the tape at their bearing.
    if (ctx.team && ctx.spotter && ctx.spotter->geo() && ctx.spotter->geo()->valid()) {
      const LatLon here = ctx.spotter->geo()->origin();
      for (const Teammate& m : ctx.team->members()) {
        if (distanceMetres(here, m.pos) > kSpotRange) continue;
        if (const auto x = tape.xFor(static_cast<float>(bearingDeg(here, m.pos)), heading.trueDeg)) {
          drawSpotSymbol(dl, {o.x + *x, o.y + 14}, 20, Affiliation::Friend);
        }
      }
    }

    // The drone: an air symbol on the tape at its bearing.
    if (ctx.drone && ctx.drone->telemetry() && ctx.spotter && ctx.spotter->geo() && ctx.spotter->geo()->valid()) {
      const LatLon here = ctx.spotter->geo()->origin();
      const LatLon there = ctx.drone->telemetry()->pos;
      if (distanceMetres(here, there) > 3) {
        if (const auto x = tape.xFor(static_cast<float>(bearingDeg(here, there)), heading.trueDeg)) {
          drawAirSymbol(dl, {o.x + *x, o.y + 14}, 24, affiliationColour(Affiliation::Friend));
        }
      }
    }

    // Bearing to the next manoeuvre while navigating: a marker on the tape,
    // or an edge chevron pointing the way to turn when it is off the tape.
    if (ctx.nav) {
      if (const auto next = ctx.nav->next()) {
        const float y = o.y + tapeH - 4;
        if (const auto x = tape.xFor(next->bearing, heading.trueDeg)) {
          const float mx = o.x + *x;
          dl.AddTriangleFilled({mx - 16, y}, {mx + 16, y}, {mx, y - 26}, theme::kWarn);
        } else {
          const bool right = geo::angleDiff(heading.trueDeg, next->bearing) > 0;
          const float ex = right ? o.x + sz.x - 20 : o.x + 20;
          const float d = right ? 14.0f : -14.0f;
          dl.AddTriangleFilled({ex - d, y - 30}, {ex - d, y}, {ex + d, y - 15}, theme::kWarn);
        }
      }
    }

    // Centre caret and digital heading readout under the tape.
    const float cx = o.x + sz.x / 2;
    dl.AddTriangleFilled({cx - 12, tapeMax.y + 14}, {cx + 12, tapeMax.y + 14}, {cx, tapeMax.y + 2},
                         theme::kPrimary);
    char buf[8];
    std::snprintf(buf, sizeof buf, "%03d", static_cast<int>(std::lround(heading.trueDeg)) % 360);
    textCentered(dl, ctx.fonts.large, theme::kLargeSize, {cx, tapeMax.y + 54.0f}, theme::kPrimary,
                 buf);
  }

 private:
  static constexpr float kSpanDeg = 100.0f;
  static constexpr double kSpotRange = 10000;  // metres
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::CompassWidget)
