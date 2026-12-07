#pragma once

#include <imgui.h>

#include "core/math.h"
#include "hud/hud_context.h"
#include "spot/spot.h"

#include <string>
#include <vector>

namespace hud {

// Battlefield-style spot markers on the HUD frame: each spot drawn where it
// is in the world, or as an arrow on the frame edge when out of view, plus
// the prompt for a pending spot. `quad` is the frame layer's pose and size.
void drawSpotsInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                     float heightM);

struct QuadHit;
// One world marker: the symbol with a label where it is in view, or an arrow
// on the edge of the canvas pointing toward it with the label stacked clear
// of other edge labels (collected in `edges`).
void drawWorldMarker(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const QuadHit& h, Affiliation a,
                     bool filled, const std::string& text, std::vector<ImVec2>& edges);

}  // namespace hud
