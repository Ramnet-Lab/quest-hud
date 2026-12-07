#pragma once

#include <imgui.h>

#include "core/math.h"
#include "hud/hud_context.h"

namespace hud {

// Radar returns drawn where they are in the world on the HUD frame: static
// returns as dim dots, moving ones (after removing own motion) bright, and
// tracked targets in brackets with range and speed. Only while "radar on".
void drawRadarInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM);

}  // namespace hud
