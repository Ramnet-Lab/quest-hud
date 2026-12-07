#pragma once

#include <string>

#include "core/command.h"

namespace hud {

class AppHost;
class AppSelector;
class Navigator;
class PositionSource;
class SafetyGovernor;
class SpotStore;
class Spotter;
class TakMesh;
class RadarScene;
class RadarSource;
class DroneSpotter;
class Radio;

// Executes text commands against the HUD. This is the single control
// surface shared by the desktop console, scripted tests and Jarvis tools.
//
//   list                         apps and where they are
//   open <app> [pip|main]        default pip
//   close <app> | close          close one app / the top app
//   swap                         exchange main and picture-in-picture
//   menu                         toggle the app selector
//   hide                         panic hide / unhide
//   moving on|off|auto           force the walking state (testing)
//   app <app> <verb> [args...]   app-specific command
//   nav to <lat> <lon>           route there and start guidance
//   nav stop | nav status        end guidance / where things stand
//   nav <verb> ...               position source command (north, calibrate, sources)
//   spot ... | tak ...           spotting and TAK mesh, see spot/spot_commands.h
//   radar ...                    radar view, see radar/radar_commands.h
//   team ...                     teammates, handoff, chat, see tak/team_commands.h
//   radio ...                    Mumble push-to-talk voice, see radio/radio_commands.h
//   drone ...                    drone link and spotting, see drone/drone_commands.h
class CommandRouter {
 public:
  CommandRouter(AppHost& apps, AppSelector& selector, SafetyGovernor& safety)
      : apps_(apps), selector_(selector), safety_(safety) {}

  // Optional services; nav commands report an error without them.
  void attach(PositionSource* position, Navigator* navigator) {
    position_ = position;
    navigator_ = navigator;
  }
  void attachRadar(RadarScene* scene, const RadarSource* source) {
    radar_ = scene;
    radarSource_ = source;
  }
  // spotter (optional) supplies the affiliation for drone spots.
  void attachDrone(DroneSpotter* drone, const Spotter* spotter) {
    drone_ = drone;
    droneAffiliationFrom_ = spotter;
  }
  void attachRadio(Radio* radio) { radio_ = radio; }
  void attachSpots(Spotter* spotter, SpotStore* store, TakMesh* tak) {
    spotter_ = spotter;
    spots_ = store;
    tak_ = tak;
  }

  // Returns a human-readable reply ("error: ..." on failure).
  std::string execute(const Command& c);

 private:
  std::string list() const;
  std::string nav(const Command& c);

  AppHost& apps_;
  AppSelector& selector_;
  SafetyGovernor& safety_;
  PositionSource* position_ = nullptr;
  Navigator* navigator_ = nullptr;
  Spotter* spotter_ = nullptr;
  SpotStore* spots_ = nullptr;
  TakMesh* tak_ = nullptr;
  RadarScene* radar_ = nullptr;
  const RadarSource* radarSource_ = nullptr;
  DroneSpotter* drone_ = nullptr;
  Radio* radio_ = nullptr;
  const Spotter* droneAffiliationFrom_ = nullptr;
};

}  // namespace hud
