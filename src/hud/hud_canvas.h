#pragma once

#include <imgui.h>

#include <memory>
#include <vector>

#include "hud/widget.h"

namespace hud {

// Owns every registered widget and lays them out by anchor on one canvas.
class HudCanvas {
 public:
  HudCanvas();
  void draw(ImDrawList& dl, ImVec2 canvasSize, const HudContext& ctx);
  size_t widgetCount() const { return widgets_.size(); }

 private:
  std::vector<std::unique_ptr<HudWidget>> widgets_;
};

}  // namespace hud
