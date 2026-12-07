// Radio: the Mumble channel, everyone in it, who is talking, and the last
// text message. Left trigger is push-to-talk anywhere in the HUD.
#include <cstdio>
#include <string>

#include "apps/hud_app.h"
#include "hud/theme.h"
#include "radio/radio.h"

namespace hud {

class RadioApp final : public HudApp {
 public:
  std::string_view id() const override { return "radio"; }
  std::string_view title() const override { return "RADIO"; }
  int order() const override { return 18; }
  bool allowMainWhileMoving() const override { return true; }  // text only, nothing to hide behind

  void draw(ImDrawList& dl, ImVec2 o, ImVec2 size, const HudContext& ctx) override {
    if (!ctx.radio) {
      dl.AddText(ctx.fonts.body, theme::kBodySize, o, theme::kWarn, "NO RADIO");
      return;
    }
    const Radio& r = *ctx.radio;
    const auto s = r.client().snapshot();
    const float line = 38;
    float y = o.y;
    auto row = [&](ImU32 col, const std::string& text, float px = 32) {
      if (y > o.y + size.y - line) return;
      dl.AddText(ctx.fonts.body, px, {o.x, y}, col, text.c_str());
      y += line;
    };

    switch (s.state) {
      case MumbleClient::State::Disconnected: row(theme::kWarn, "OFF   radio connect <host>"); break;
      case MumbleClient::State::Connecting: row(theme::kWarn, "CONNECTING..."); break;
      case MumbleClient::State::Failed: row(theme::kWarn, "FAILED: " + s.error, 26); break;
      case MumbleClient::State::Connected:
        row(r.transmitting() ? IM_COL32(255, 70, 70, 250) : theme::kPrimary,
            (r.transmitting() ? "TX  " : "RX  ") + s.channel + (r.tone() ? "  (test tone)" : ""));
        break;
    }
    if (s.state != MumbleClient::State::Connected) return;
    y += line * 0.3f;
    for (const auto& u : s.users) {
      if (u.channel != s.channel) continue;
      row(u.talking ? theme::kPrimary : theme::kDim,
          std::string(u.talking ? "> " : "  ") + u.name + (u.self ? " (you)" : "") + (u.muted ? "  muted" : ""));
    }
    const auto [from, text] = r.lastText();
    if (!text.empty()) {
      y = o.y + size.y - line;
      row(theme::kDim, from + ": " + text, 26);
    }
  }
};

}  // namespace hud

HUD_REGISTER_APP(hud::RadioApp)
