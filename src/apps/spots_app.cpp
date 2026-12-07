// Spots: every spot with its SALUTE report, nearest first. Fill in the
// report with "spot size S1 3 pax" and friends (Jarvis will take it by voice).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "apps/hud_app.h"
#include "hud/spot_symbol.h"
#include "hud/theme.h"
#include "nav/mgrs.h"
#include "spot/spot_store.h"
#include "spot/spotter.h"

namespace hud {

class SpotsApp final : public HudApp {
 public:
  std::string_view id() const override { return "spots"; }
  std::string_view title() const override { return "SPOTS"; }
  int order() const override { return 15; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (!ctx.spots || ctx.spots->all().empty()) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kDim, "No spots. Point and pull the trigger.");
      return;
    }
    const auto& geo = ctx.spotter ? ctx.spotter->geo() : std::nullopt;
    const bool located = geo && geo->valid();

    std::vector<const Spot*> list;
    for (const Spot& s : ctx.spots->all()) list.push_back(&s);
    if (located) {
      std::stable_sort(list.begin(), list.end(), [&](const Spot* a, const Spot* b) {
        return distanceMetres(geo->origin(), a->pos) < distanceMetres(geo->origin(), b->pos);
      });
    }

    const float rowH = 46;
    float y = o.y;
    char buf[160];
    for (const Spot* s : list) {
      const bool detail = s == list.front();  // the nearest gets the full report
      const float need = detail ? rowH * 4 : rowH;
      if (y + need > o.y + size.y) break;
      drawSpotSymbol(dl, {o.x + 24, y + 22}, 34, s->affiliation, !s->isLine());
      const ImU32 col = affiliationColour(s->affiliation);
      std::string where = s->isLine() ? "LINE " + std::to_string(static_cast<int>(std::lround(s->bearing)))
                                      : formatMgrs(toMgrs(s->pos));
      std::string range;
      if (located && !s->isLine()) {
        std::snprintf(buf, sizeof buf, "  %.0fm %03.0f", distanceMetres(geo->origin(), s->pos),
                      bearingDeg(geo->origin(), s->pos));
        range = buf;
      }
      std::snprintf(buf, sizeof buf, "%-8s %s%s  %s %s", s->label.c_str(), where.c_str(), range.c_str(),
                    toDtg(s->time).c_str(), s->remote ? "TAK" : methodName(s->method));
      dl.AddText(ctx.fonts.body, 34, {o.x + 56, y + 4}, col, buf);
      y += rowH;
      if (!detail) continue;
      auto field = [](const std::string& v) { return v.empty() ? std::string("-") : v; };
      const std::string lines[3] = {"S " + field(s->salute.size) + "   A " + field(s->salute.activity),
                                    "U " + field(s->salute.unit), "E " + field(s->salute.equipment)};
      for (const auto& l : lines) {
        dl.AddText(ctx.fonts.body, 32, {o.x + 76, y + 4}, theme::kPrimary, l.c_str());
        y += rowH;
      }
    }
  }
};

}  // namespace hud

HUD_REGISTER_APP(hud::SpotsApp)
