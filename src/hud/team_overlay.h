#pragma once

#include <imgui.h>

#include "core/math.h"
#include "hud/hud_context.h"

namespace hud {

// Teammates from TAK drawn where they are (friendly unit symbol, callsign,
// distance), and a target handed to the user: a pulsing ring on it and a
// banner until they acknowledge (A, or "team ack").
void drawTeamInView(ImDrawList& dl, ImVec2 canvas, const HudContext& ctx, const Pose& quad, float widthM,
                    float heightM);

}  // namespace hud
