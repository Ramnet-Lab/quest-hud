#pragma once

#include <imgui.h>

#include "core/math.h"
#include "hud/hud_context.h"

namespace hud {

// The user's drone drawn where it is in the sky (friendly air symbol with
// height and distance), and where its camera looks on the ground.
void drawDroneInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM);

// Friendly-air frame (MIL-STD-2525: a dome open at the bottom), centred at c.
void drawAirSymbol(ImDrawList& dl, ImVec2 c, float size, ImU32 col);

}  // namespace hud
