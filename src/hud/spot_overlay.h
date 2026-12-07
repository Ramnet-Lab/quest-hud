#pragma once

#include <imgui.h>

#include "core/math.h"
#include "hud/hud_context.h"

namespace hud {

// Battlefield-style spot markers on the HUD frame: each spot drawn where it
// is in the world, or as an arrow on the frame edge when out of view, plus
// the prompt for a pending spot. `quad` is the frame layer's pose and size.
void drawSpotsInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM);

}  // namespace hud
