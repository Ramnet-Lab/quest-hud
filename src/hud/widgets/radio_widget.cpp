// Radio line under the clock: channel, TX while transmitting, and who is
// talking. Hidden while the radio is off.
#include <string>

#include "hud/theme.h"
#include "hud/widget.h"
#include "radio/radio.h"

namespace hud {

class RadioWidget final : public HudWidget {
 public:
  std::string_view id() const override { return "radio"; }
  Anchor anchor() const override { return Anchor::BottomRight; }
  ImVec2 size(ImVec2) const override { return {560.0f, 60.0f}; }

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 sz, const HudContext& ctx) override {
    if (!ctx.radio) return;
    const Radio& r = *ctx.radio;
    const auto s = r.client().snapshot();
    if (s.state == MumbleClient::State::Disconnected && !r.transmitting()) return;
    dl.AddRectFilled(o, {o.x + sz.x, o.y + sz.y}, theme::kBackdrop, 8.0f);

    std::string text;
    ImU32 col = theme::kPrimary;
    if (s.state == MumbleClient::State::Failed) {
      text = "RADIO FAIL";
      col = theme::kWarn;
    } else if (s.state == MumbleClient::State::Connecting) {
      text = "RADIO ...";
      col = theme::kWarn;
    } else if (r.transmitting()) {
      text = "TX " + s.channel;
      col = IM_COL32(255, 70, 70, 250);
    } else {
      std::string talkers;
      for (const auto& u : s.users) {
        if (u.talking && !u.self) talkers += (talkers.empty() ? "" : ",") + u.name;
      }
      text = talkers.empty() ? "RADIO " + s.channel : "RX " + talkers;
      col = talkers.empty() ? theme::kDim : theme::kPrimary;
    }
    if (r.transmitting()) dl.AddCircleFilled({o.x + 26, o.y + sz.y / 2}, 11, col);
    dl.AddText(ctx.fonts.body, theme::kBodySize, {o.x + 46, o.y + 10}, col, text.c_str());
  }
};

}  // namespace hud

HUD_REGISTER_WIDGET(hud::RadioWidget)
