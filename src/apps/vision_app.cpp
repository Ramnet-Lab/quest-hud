// Vision mode picker. Lists modes now; milestone 6 makes them render.
#include <array>
#include <string>

#include "apps/hud_app.h"
#include "hud/theme.h"

namespace hud {

class VisionApp final : public HudApp {
 public:
  std::string_view id() const override { return "vision"; }
  std::string_view title() const override { return "VISION"; }
  int order() const override { return 20; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2, const HudContext& ctx) override {
    float y = o.y;
    for (size_t i = 0; i < kModes.size(); ++i) {
      const bool active = i == active_;
      const std::string row = std::string(active ? "> " : "  ") + kModes[i];
      dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x, y}, active ? theme::kPrimary : theme::kDim,
                 row.c_str());
      y += 48;
    }
  }

  // "app vision set depth"
  std::string handleCommand(const Command& c) override {
    if (c.verb != "set" || c.args.empty()) return {};
    for (size_t i = 0; i < kModes.size(); ++i) {
      if (c.args[0] == kIds[i]) {
        active_ = i;
        return std::string("vision mode ") + kIds[i] + " (rendering arrives in milestone 6)";
      }
    }
    return "unknown vision mode " + c.args[0];
  }

 private:
  static constexpr std::array<const char*, 6> kIds = {"passthrough", "depth",   "edge",
                                                      "night",       "thermal", "usb-thermal"};
  static constexpr std::array<const char*, 6> kModes = {
      "PASSTHROUGH", "DEPTH", "EDGE", "NIGHT", "FALSE-COLOR THERMAL", "USB THERMAL (none)"};
  size_t active_ = 0;
};

}  // namespace hud

HUD_REGISTER_APP(hud::VisionApp)
