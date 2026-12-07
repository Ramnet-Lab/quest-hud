#include "hud/spot_symbol.h"

namespace hud {

ImU32 affiliationColour(Affiliation a, int alpha) {
  switch (a) {
    case Affiliation::Hostile: return IM_COL32(255, 70, 70, alpha);
    case Affiliation::Friend: return IM_COL32(110, 200, 255, alpha);
    case Affiliation::Neutral: return IM_COL32(120, 240, 120, alpha);
    case Affiliation::Unknown: return IM_COL32(255, 240, 110, alpha);
  }
  return IM_COL32(255, 255, 255, alpha);
}

void drawSpotSymbol(ImDrawList& dl, ImVec2 c, float size, Affiliation a, bool filled) {
  const ImU32 col = affiliationColour(a);
  const ImU32 fill = affiliationColour(a, filled ? 150 : 0);
  const ImU32 edge = IM_COL32(0, 0, 0, 220);
  const float h = size / 2;
  const float line = size * 0.09f;
  switch (a) {
    case Affiliation::Hostile: {
      const ImVec2 p[4] = {{c.x, c.y - h}, {c.x + h, c.y}, {c.x, c.y + h}, {c.x - h, c.y}};
      if (filled) dl.AddConvexPolyFilled(p, 4, fill);
      dl.AddPolyline(p, 4, edge, ImDrawFlags_Closed, line + 3);
      dl.AddPolyline(p, 4, col, ImDrawFlags_Closed, line);
      break;
    }
    case Affiliation::Friend:
    case Affiliation::Neutral: {
      const float w = a == Affiliation::Friend ? h * 1.5f : h * 0.9f;
      const float hh = a == Affiliation::Friend ? h * 0.8f : h * 0.9f;
      const ImVec2 lo{c.x - w, c.y - hh}, hi{c.x + w, c.y + hh};
      if (filled) dl.AddRectFilled(lo, hi, fill);
      dl.AddRect(lo, hi, edge, 0, 0, line + 3);
      dl.AddRect(lo, hi, col, 0, 0, line);
      break;
    }
    case Affiliation::Unknown: {
      const float r = h * 0.45f;
      for (const ImVec2 o : {ImVec2{0, -r}, ImVec2{r, 0}, ImVec2{0, r}, ImVec2{-r, 0}}) {
        if (filled) dl.AddCircleFilled({c.x + o.x, c.y + o.y}, r, fill);
        dl.AddCircle({c.x + o.x, c.y + o.y}, r, col, 0, line);
      }
      break;
    }
  }
}

}  // namespace hud
