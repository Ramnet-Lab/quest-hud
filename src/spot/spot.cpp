#include "spot/spot.h"

namespace hud {

const char* affiliationName(Affiliation a) {
  switch (a) {
    case Affiliation::Hostile: return "hostile";
    case Affiliation::Friend: return "friend";
    case Affiliation::Neutral: return "neutral";
    case Affiliation::Unknown: return "unknown";
  }
  return "unknown";
}

bool parseAffiliation(std::string_view s, Affiliation& out) {
  if (s == "hostile" || s == "h" || s == "enemy") out = Affiliation::Hostile;
  else if (s == "friend" || s == "f" || s == "friendly") out = Affiliation::Friend;
  else if (s == "neutral" || s == "n") out = Affiliation::Neutral;
  else if (s == "unknown" || s == "u") out = Affiliation::Unknown;
  else return false;
  return true;
}

const char* methodName(SpotMethod m) {
  switch (m) {
    case SpotMethod::Depth: return "depth";
    case SpotMethod::Dialled: return "dialled";
    case SpotMethod::Stadiametric: return "stadia";
    case SpotMethod::Triangulated: return "triangulated";
    case SpotMethod::BearingOnly: return "bearing";
    case SpotMethod::Manual: return "manual";
    case SpotMethod::Drone: return "uav";
    case SpotMethod::Remote: return "remote";
  }
  return "?";
}

}  // namespace hud
