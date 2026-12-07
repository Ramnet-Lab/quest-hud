#pragma once

#include <imgui.h>

#include <cfloat>
#include <cmath>

namespace hud {

inline ImVec2 textSize(ImFont* font, float px, const char* text) {
  return font->CalcTextSizeA(px, FLT_MAX, 0.0f, text);
}

// Draws text with its centre at `center`.
inline void textCentered(ImDrawList& dl, ImFont* font, float px, ImVec2 center, ImU32 col,
                         const char* text) {
  const ImVec2 s = textSize(font, px, text);
  dl.AddText(font, px, ImVec2(center.x - s.x / 2, center.y - s.y / 2), col, text);
}

// Turn arrow: a stem coming up from below that bends by `angleDeg`
// (negative = left, 180 = U-turn) and ends in an arrowhead.
inline void drawTurnArrow(ImDrawList& dl, ImVec2 centre, float size, float angleDeg, ImU32 col) {
  const float thick = size * 0.14f;
  const ImVec2 base{centre.x, centre.y + size * 0.5f};
  const ImVec2 bend{centre.x, centre.y};
  const float a = angleDeg * 3.14159265f / 180.0f;
  const float len = std::abs(angleDeg) > 150 ? size * 0.3f : size * 0.45f;
  ImVec2 tip{bend.x + std::sin(a) * len, bend.y - std::cos(a) * len};
  if (std::abs(angleDeg) > 150) {  // U-turn: loop back down on the left
    const ImVec2 top{bend.x, bend.y - size * 0.3f};
    const ImVec2 over{bend.x - size * 0.35f, top.y};
    tip = {over.x, bend.y + size * 0.15f};
    dl.AddLine(base, top, col, thick);
    dl.AddLine(top, over, col, thick);
    dl.AddLine(over, tip, col, thick);
  } else {
    dl.AddLine(base, bend, col, thick);
    dl.AddLine(bend, tip, col, thick);
  }
  // Arrowhead along the last segment's direction.
  const float dir = std::abs(angleDeg) > 150 ? 3.14159265f : a;
  const float h = size * 0.22f;
  const ImVec2 f{std::sin(dir), -std::cos(dir)};
  const ImVec2 side{-f.y, f.x};
  dl.AddTriangleFilled({tip.x + f.x * h, tip.y + f.y * h},
                       {tip.x + side.x * h * 0.7f, tip.y + side.y * h * 0.7f},
                       {tip.x - side.x * h * 0.7f, tip.y - side.y * h * 0.7f}, col);
}

}  // namespace hud
