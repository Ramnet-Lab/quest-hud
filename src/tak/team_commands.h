#pragma once

#include <string>

#include "core/command.h"

namespace hud {

class SpotStore;
class TakMesh;
struct LatLon;

//   team                        roster: callsign, distance, bearing, age
//   team send <spot> <callsign> hand a spot to a teammate (they must ACK)
//   team ack                    acknowledge the newest handoff to you
//   team chat <callsign|all> <text...>
//   team log                    recent chat and handoffs
std::string teamCommand(const Command& c, TakMesh& mesh, SpotStore& spots, const LatLon* here);

}  // namespace hud
