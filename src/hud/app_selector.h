#pragma once

#include <imgui.h>

#include <optional>

#include "apps/app_host.h"
#include "hud/hud_context.h"
#include "hud/input.h"

namespace hud {

// Radial app menu drawn on the HUD frame. Thumbstick picks an app, trigger
// opens it picture-in-picture, A opens it in the main view, B cancels.
class AppSelector {
 public:
  bool isOpen() const { return open_; }
  void toggle() { open_ = !open_; highlighted_.reset(); }

  // Consumes input while open.
  void handle(const InputEvents& in, AppHost& host, bool moving);
  void draw(ImDrawList& dl, ImVec2 canvas, const AppHost& host, const HudContext& ctx) const;

 private:
  bool open_ = false;
  std::optional<int> highlighted_;
};

}  // namespace hud
