// Quick notes: "app notes add <text>", "app notes clear".
#include <deque>
#include <string>

#include "apps/hud_app.h"
#include "hud/theme.h"

namespace hud {

class NotesApp final : public HudApp {
 public:
  std::string_view id() const override { return "notes"; }
  std::string_view title() const override { return "NOTES"; }
  int order() const override { return 40; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (notes_.empty()) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kDim, "No notes");
      return;
    }
    float y = o.y;
    for (const auto& n : notes_) {
      if (y + 48 > o.y + size.y) break;
      const std::string row = "- " + n;
      dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x, y}, theme::kPrimary, row.c_str());
      y += 48;
    }
  }

  std::string handleCommand(const Command& c) override {
    if (c.verb == "add" && !c.args.empty()) {
      notes_.push_front(c.rest(0));
      if (notes_.size() > kMax) notes_.pop_back();
      return "note added";
    }
    if (c.verb == "clear") {
      notes_.clear();
      return "notes cleared";
    }
    return {};
  }

 private:
  static constexpr size_t kMax = 50;
  std::deque<std::string> notes_;  // newest first
};

}  // namespace hud

HUD_REGISTER_APP(hud::NotesApp)
