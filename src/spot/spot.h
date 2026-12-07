#pragma once

#include <ctime>
#include <string>
#include <string_view>

#include "nav/web_mercator.h"

namespace hud {

// MIL-STD-2525 standard identity, the part that sets a marker's frame shape
// and colour (and the second field of a CoT type, "a-h-G").
enum class Affiliation { Hostile, Friend, Neutral, Unknown };

// How a spot's position was found.
enum class SpotMethod {
  Depth,         // headset depth sensor gave the range
  Dialled,       // range dialled by the user (brackets fitted by eye)
  Stadiametric,  // range from the target's size in the camera image
  Triangulated,  // two bearing lines from different places
  BearingOnly,   // a line of bearing from the observer, range unknown
  Manual,        // typed coordinates
  Drone,         // picked on a drone's camera image, projected to the ground
  Remote,        // received from another TAK user
};

// SALUTE report: Size, Activity, Location, Unit, Time, Equipment. Location
// and time are not stored here: they are the spot's position (as an MGRS
// grid) and observation time, filled in when the spot is tagged.
struct Salute {
  std::string size, activity, unit, equipment;
};

struct Spot {
  std::string uid;    // globally unique; also the CoT event uid
  std::string label;  // short marker text: "S3", or a remote callsign
  LatLon pos;         // the spot; for a bearing line, the observer
  double bearing = 0; // true bearing from observer (BearingOnly; else as tagged)
  double range = 0;   // metres from observer when tagged; 0 when unknown
  Affiliation affiliation = Affiliation::Hostile;
  SpotMethod method = SpotMethod::Manual;
  Salute salute;
  std::time_t time = 0;   // observed
  std::time_t stale = 0;  // remote: removed after this; 0 = never
  bool remote = false;
  std::string source;     // callsign of the reporter, for remote spots

  bool isLine() const { return method == SpotMethod::BearingOnly; }
};

const char* affiliationName(Affiliation a);
bool parseAffiliation(std::string_view s, Affiliation& out);
const char* methodName(SpotMethod m);

}  // namespace hud
