#pragma once

#include <string>

#include "core/command.h"

namespace hud {

class Radio;

//   radio connect <host> [port] [channel]   user = callsign; password from HUD_MUMBLE_PASSWORD,
//                                           certificate pin from HUD_MUMBLE_FINGERPRINT
//   radio disconnect
//   radio join <channel>
//   radio ptt on|off                         latch transmit (the left trigger is push-to-talk)
//   radio text <message>                     text to the channel
//   radio status | users
std::string radioCommand(const Command& c, Radio& radio, const std::string& callsign);

}  // namespace hud
