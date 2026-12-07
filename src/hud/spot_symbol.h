#pragma once

#include <imgui.h>

#include "spot/spot.h"

namespace hud {

// MIL-STD-2525 frame colours.
ImU32 affiliationColour(Affiliation a, int alpha = 235);

// MIL-STD-2525 frame shape for a ground unit: hostile diamond, friend
// rectangle, neutral square, unknown quatrefoil. `size` is the height.
// Outlined only when `filled` is false (pending or estimated).
void drawSpotSymbol(ImDrawList& dl, ImVec2 centre, float size, Affiliation a, bool filled = true);

}  // namespace hud
