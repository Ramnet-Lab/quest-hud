#pragma once

#include <imgui.h>

namespace hud::theme {

inline constexpr ImU32 kPrimary = IM_COL32(90, 255, 180, 235);
inline constexpr ImU32 kDim = IM_COL32(90, 255, 180, 130);
inline constexpr ImU32 kWarn = IM_COL32(255, 190, 60, 240);
inline constexpr ImU32 kBackdrop = IM_COL32(0, 12, 8, 120);
// Multiplies map tiles: pulls bright map colours toward the HUD green.
inline constexpr ImU32 kMapTint = IM_COL32(150, 255, 200, 215);

inline constexpr float kBodySize = 38.0f;
inline constexpr float kLargeSize = 62.0f;
inline constexpr float kMargin = 24.0f;
inline constexpr float kLine = 2.5f;

}  // namespace hud::theme
