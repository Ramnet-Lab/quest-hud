#pragma once

#include <string>

#include "core/command.h"

namespace hud {

class Spotter;
class SpotStore;
class TakMesh;

// Text commands for spotting and TAK, used by the console now and Jarvis
// later. `c.args[0]` is the sub-verb ("spot mark 200" -> args {mark, 200}).
//
//   spot mark [range_m]          spot along the pointing ray (or gaze); with a
//                                range it is placed at once, else it pends
//   spot range <m> | place | line | cancel     finish a pending spot
//   spot auto                    range the pending spot from the camera image
//   spot target <preset|metres>  known height for stadiametric ranging
//   spot aim gaze|hand           what points: head, or controller/hand (default)
//   spot at <lat> <lon>          spot by coordinates
//   spot aff <affiliation> [id]  default for new spots, or change one spot
//   spot size|activity|unit|equipment <id> <text>   SALUTE fields
//   spot list | info <id> | del <id>|all            id: S3, uid or "last"
std::string spotCommand(const Command& c, Spotter& spotter, SpotStore& store);

//   tak on|off|status            UDP multicast mesh (239.2.3.1:6969)
//   tak callsign <name>
std::string takCommand(const Command& c, TakMesh& mesh);

}  // namespace hud
