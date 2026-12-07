#pragma once

#include <imgui.h>

#include "hud/hud_context.h"

namespace hud {

// Draws the border and title bar of an app panel and returns the content
// rectangle (origin, size) left for the app.
struct ContentRect {
  ImVec2 origin;
  ImVec2 size;
};

ContentRect drawPanelChrome(ImDrawList& dl, ImVec2 size, const char* title, const char* tag,
                            const HudContext& ctx);

}  // namespace hud
