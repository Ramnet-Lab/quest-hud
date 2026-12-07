#include "radio/radio_commands.h"

#include <cstdio>
#include <cstdlib>

#include "radio/radio.h"

namespace hud {
namespace {

const char* stateName(MumbleClient::State s) {
  switch (s) {
    case MumbleClient::State::Disconnected: return "off";
    case MumbleClient::State::Connecting: return "connecting";
    case MumbleClient::State::Connected: return "connected";
    case MumbleClient::State::Failed: return "failed";
  }
  return "?";
}

std::string joined(const Command& c, size_t from) {
  std::string out;
  for (size_t i = from; i < c.args.size(); ++i) out += (i > from ? " " : "") + c.args[i];
  return out;
}

}  // namespace

std::string radioCommand(const Command& c, Radio& radio, const std::string& callsign) {
  const std::string verb = c.args.empty() ? "status" : c.args[0];
  if (verb == "connect") {
    if (c.args.size() < 2) return "error: radio connect <host> [port] [channel]";
    MumbleClient::Config cfg;
    cfg.host = c.args[1];
    if (c.args.size() >= 3) cfg.port = std::atoi(c.args[2].c_str());
    if (c.args.size() >= 4) cfg.channel = joined(c, 3);
    cfg.username = callsign;
    if (const char* pw = std::getenv("HUD_MUMBLE_PASSWORD")) cfg.password = pw;
    if (const char* fp = std::getenv("HUD_MUMBLE_FINGERPRINT")) cfg.fingerprint = fp;
    if (cfg.port <= 0 || cfg.port > 65535) return "error: bad port";
    radio.connect(cfg);
    return "radio connecting to " + cfg.host + ":" + std::to_string(cfg.port) + " as " + callsign;
  }
  if (verb == "disconnect") {
    radio.disconnect();
    return "radio off";
  }
  if (verb == "join") {
    if (c.args.size() < 2) return "error: radio join <channel>";
    radio.client().joinChannel(joined(c, 1));
    return "joining " + joined(c, 1);
  }
  if (verb == "ptt") {
    if (c.args.size() != 2 || (c.args[1] != "on" && c.args[1] != "off")) return "error: radio ptt on|off";
    radio.setLatch(c.args[1] == "on");
    return radio.latched() ? "transmitting" : "transmit off";
  }
  if (verb == "text") {
    if (c.args.size() < 2) return "error: radio text <message>";
    radio.client().sendText(joined(c, 1));
    return "sent";
  }
  const auto s = radio.client().snapshot();
  if (verb == "users") {
    std::string out;
    for (const auto& u : s.users) {
      out += (out.empty() ? "" : " | ") + u.name + (u.self ? "*" : "") + " [" + u.channel + "]" +
             (u.talking ? " TALKING" : "") + (u.muted ? " muted" : "");
    }
    return out.empty() ? "nobody (not connected?)" : out;
  }
  if (verb == "status") {
    char buf[320];
    std::snprintf(buf, sizeof buf, "radio %s%s%s, channel %s, %zu users, %s, sent %d frames, heard %d, audio %s%s%s",
                  stateName(s.state), s.error.empty() ? "" : ": ", s.error.c_str(),
                  s.channel.empty() ? "-" : s.channel.c_str(), s.users.size(),
                  radio.transmitting() ? "TRANSMITTING" : "receive", radio.framesSent(), radio.framesReceived(),
                  radio.audioOpen() ? "on" : "off", radio.tone() ? ", test tone" : "",
                  s.fingerprint.empty() ? "" : (", cert " + s.fingerprint.substr(0, 16) + "...").c_str());
    return buf;
  }
  return "error: radio connect|disconnect|join|ptt|text|status|users";
}

}  // namespace hud
