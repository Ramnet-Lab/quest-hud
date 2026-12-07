#pragma once

#include <atomic>
#include <memory>
#include <string>

#include "core/command.h"
#include "drone/drone_link.h"
#include "nav/position_source.h"
#include "nav/navigator.h"
#include "nav/tile_store.h"
#include "platform/system_status.h"
#include "radar/radar_source.h"
#include "radio/radio.h"
#include "spot/spot_store.h"
#include "tak/tak_mesh.h"
#include "vision/camera_source.h"

namespace hud {

// What each platform (desktop simulator, Quest) plugs into the app.
struct PlatformServices {
  std::unique_ptr<PositionSource> position;
  std::unique_ptr<SystemStatus> system;
  std::unique_ptr<TileStore> tiles;        // optional: map tiles
  std::unique_ptr<Navigator> navigator;    // optional: routing and guidance
  std::unique_ptr<SpotStore> spots;        // optional: spotting
  std::unique_ptr<RadarSource> radar;      // optional: mmWave radar frames from the Pi bridge
  std::unique_ptr<CameraSource> camera;    // optional: camera frames for auto ranging
  std::unique_ptr<DroneLink> drone;      // optional: drone bridge (DJI app) telemetry and video
  std::unique_ptr<Radio> radio;          // optional: Mumble push-to-talk voice
  std::unique_ptr<TakMesh> tak;            // optional: TAK mesh (needs spots), off until "tak on"
  std::shared_ptr<CommandQueue> commands;  // text commands from outside the frame loop
  std::string assetDir;
};

// Wires the XR runtime, the HUD and the platform services together and runs
// the frame loop until the session ends or `quit` is set.
class HudApplication {
 public:
  explicit HudApplication(PlatformServices services);
  int run(const std::atomic<bool>& quit);

 private:
  PlatformServices services_;
};

}  // namespace hud
