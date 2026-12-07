#pragma once

#include <imgui.h>

#include <string_view>

#include "core/registry.h"
#include "hud/hud_context.h"

namespace hud {

enum class Anchor { TopLeft, TopCenter, TopRight, BottomLeft, BottomCenter, BottomRight, RightCenter };

// One always-on element of the HUD frame (compass, clock, status...).
// The canvas sizes and places widgets by anchor; widgets only draw.
class HudWidget {
 public:
  virtual ~HudWidget() = default;

  virtual std::string_view id() const = 0;
  virtual Anchor anchor() const = 0;
  // Lower draws first / sits closer to the anchor edge.
  virtual int order() const { return 0; }
  virtual ImVec2 size(ImVec2 canvas) const = 0;
  virtual void draw(ImDrawList& dl, ImVec2 origin, ImVec2 size, const HudContext& ctx) = 0;
};

using WidgetRegistry = Registry<HudWidget>;

}  // namespace hud

// Registers a widget from its own .cpp. Adding a widget = adding one file.
#define HUD_REGISTER_WIDGET(Class)                                                    \
  namespace {                                                                         \
  const bool kRegistered =                                                     \
      ::hud::WidgetRegistry::add(#Class, [] { return std::make_unique<Class>(); }); \
  }
