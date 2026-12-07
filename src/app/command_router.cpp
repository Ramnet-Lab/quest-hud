#include "app/command_router.h"

#include <optional>

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "apps/app_host.h"
#include "core/safety_governor.h"
#include "hud/app_selector.h"
#include "nav/navigator.h"
#include "nav/position_source.h"
#include "drone/drone_commands.h"
#include "radio/radio_commands.h"
#include "tak/tak_mesh.h"
#include "tak/team_commands.h"
#include "radar/radar_commands.h"
#include "spot/spotter.h"
#include "spot/spot_commands.h"

namespace hud {

std::string CommandRouter::list() const {
  std::string out;
  for (const auto& a : apps_.apps()) {
    if (!out.empty()) out += ", ";
    out += std::string(a->id()) + "=" + placementName(apps_.placementOf(a.get()));
  }
  return out;
}

std::string CommandRouter::execute(const Command& c) {
  const bool moving = safety_.moving();

  if (c.verb == "list") return list();

  if (c.verb == "open") {
    if (c.args.empty()) return "error: open <app> [pip|main]";
    Placement wanted = Placement::Pip;
    if (c.args.size() > 1) {
      if (c.args[1] == "main") {
        wanted = Placement::Main;
      } else if (c.args[1] != "pip") {
        return "error: placement must be pip or main";
      }
    }
    const Placement got = apps_.open(c.args[0], wanted, moving);
    if (got == Placement::Hidden) return "error: no app named " + c.args[0];
    std::string reply = c.args[0] + " opened in " + placementName(got);
    if (got != wanted) reply += " (main view locked while moving)";
    return reply;
  }

  if (c.verb == "close") {
    if (c.args.empty()) {
      apps_.closeTop();
      return "closed top app";
    }
    if (!apps_.find(c.args[0])) return "error: no app named " + c.args[0];
    apps_.close(c.args[0]);
    return c.args[0] + " closed";
  }

  if (c.verb == "swap") {
    apps_.swap(moving);
    return list();
  }

  if (c.verb == "menu") {
    selector_.toggle();
    return selector_.isOpen() ? "selector open" : "selector closed";
  }

  if (c.verb == "hide") {
    safety_.toggleHidden();
    return safety_.hidden() ? "HUD hidden" : "HUD shown";
  }

  if (c.verb == "moving") {
    const std::string arg = c.args.empty() ? "" : c.args[0];
    if (arg == "on") safety_.setOverride(true);
    else if (arg == "off") safety_.setOverride(false);
    else if (arg == "auto") safety_.setOverride(std::nullopt);
    else return "error: moving on|off|auto";
    return "moving override " + arg;
  }

  if (c.verb == "app") {
    if (c.args.size() < 2) return "error: app <app> <verb> [args]";
    HudApp* app = apps_.find(c.args[0]);
    if (!app) return "error: no app named " + c.args[0];
    Command sub{c.args[1], {c.args.begin() + 2, c.args.end()}};
    std::string reply = app->handleCommand(sub);
    return reply.empty() ? "error: " + c.args[0] + " does not understand " + c.args[1] : reply;
  }

  if (c.verb == "nav") return nav(c);

  if (c.verb == "spot") {
    if (!spotter_ || !spots_) return "error: spotting not available";
    return spotCommand(c, *spotter_, *spots_);
  }
  if (c.verb == "drone") {
    if (!drone_) return "error: drone link not available";
    return droneCommand(c, *drone_, droneAffiliationFrom_ ? droneAffiliationFrom_->affiliation : Affiliation::Hostile);
  }
  if (c.verb == "radar") {
    if (!radar_ || !radarSource_) return "error: radar not available";
    return radarCommand(c, *radar_, *radarSource_);
  }
  if (c.verb == "radio") {
    if (!radio_) return "error: radio not available";
    return radioCommand(c, *radio_, tak_ ? tak_->config().self.callsign : std::string("HUD"));
  }
  if (c.verb == "team") {
    if (!tak_ || !spots_) return "error: TAK not available";
    std::optional<LatLon> here;
    if (position_ && position_->fix().valid) here = LatLon{position_->fix().latitude, position_->fix().longitude};
    return teamCommand(c, *tak_, *spots_, here ? &*here : nullptr);
  }
  if (c.verb == "tak") {
    if (!tak_) return "error: TAK not available";
    return takCommand(c, *tak_);
  }

  return "error: unknown command " + c.verb;
}

std::string CommandRouter::nav(const Command& c) {
  if (c.args.empty()) return "error: nav to <lat> <lon> | stop | status | north | calibrate";
  const std::string& verb = c.args[0];
  char buf[160];
  if (verb == "to" || verb == "stop" || verb == "status") {
    if (!navigator_) return "error: navigation not available";
    if (verb == "stop") {
      navigator_->cancel();
      return "navigation stopped";
    }
    if (verb == "status") {
      std::snprintf(buf, sizeof buf, "%s via %.*s", navigator_->stateName(),
                    static_cast<int>(navigator_->providerName().size()),
                    navigator_->providerName().data());
      std::string out = buf;
      if (auto n = navigator_->next()) {
        std::snprintf(buf, sizeof buf, ", next %s in %.0f m, %.0f m to go", turnLabel(n->turn),
                      n->distance, navigator_->remaining());
        out += buf;
      }
      if (!navigator_->message().empty()) out += ": " + navigator_->message();
      return out;
    }
    if (c.args.size() != 3) return "error: nav to <lat> <lon>";
    char* endLat = nullptr;
    char* endLon = nullptr;
    const double lat = std::strtod(c.args[1].c_str(), &endLat);
    const double lon = std::strtod(c.args[2].c_str(), &endLon);
    if (*endLat || *endLon || std::abs(lat) > 90 || std::abs(lon) > 180) {
      return "error: nav to <lat> <lon> in degrees";
    }
    navigator_->navigateTo({lat, lon});
    return "routing";
  }
  if (!position_) return "error: no position source";
  Command sub{verb, {c.args.begin() + 1, c.args.end()}};
  std::string reply = position_->handleCommand(sub);
  return reply.empty() ? "error: nav does not understand " + verb : reply;
}

}  // namespace hud
