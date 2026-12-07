// Desktop entry point: runs the HUD against any OpenXR runtime on macOS/Linux,
// normally Meta XR Simulator (see tools/run-in-xrsim.sh). Type commands on
// stdin ("open map main", "moving on", "help" lists them in command_router.h).
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <optional>
#include <random>
#include <string>
#include <thread>

#include "app/hud_application.h"
#include "core/log.h"
#include "drone/drone_link.h"
#include "radio/radio.h"
#include "nav/fused_source.h"
#include "nav/google_tiles.h"
#include "nav/manual_source.h"
#include "nav/phone_source.h"
#include "nav/route_providers.h"
#include "nav/tile_store.h"
#include "net/http.h"
#include "platform/desktop/desktop_system_status.h"
#include "spot/spot_store.h"
#include "tak/tak_mesh.h"
#include "vision/image_file_camera.h"

namespace {
std::atomic<bool> gQuit{false};
void onSignal(int) { gQuit = true; }

const char* env(const char* name, const char* fallback) {
  const char* v = std::getenv(name);
  return v && *v ? v : fallback;
}

// HUD_START_POS="lat,lon" gives the manual source a starting fix.
std::optional<hud::LatLon> startPosition() {
  const char* v = std::getenv("HUD_START_POS");
  hud::LatLon p;
  if (!v || std::sscanf(v, "%lf,%lf", &p.lat, &p.lon) != 2) return std::nullopt;
  return p;
}

hud::net::HttpFn makeHttp() {
  return [](const hud::net::HttpRequest& r) {
    return hud::net::httpRequest(r, "QuestHud/0.1 (development build)");
  };
}

// Position: phone companion (UDP) when it is sending, else the manual
// source. A BLE GPS puck will join the external list the same way.
std::unique_ptr<hud::PositionSource> makePosition() {
  const char* north = std::getenv("HUD_NORTH_OFFSET_DEG");
  auto manual = std::make_unique<hud::ManualSource>(north ? std::strtof(north, nullptr) : 0.0f,
                                                    startPosition());
  std::vector<std::unique_ptr<hud::PositionSource>> external;
  external.push_back(std::make_unique<hud::PhoneSource>(std::atoi(env("HUD_PHONE_PORT", "47800"))));
  return std::make_unique<hud::FusedSource>(std::move(manual), std::move(external));
}

// Map tiles: Google Map Tiles API when GOOGLE_MAPS_API_KEY is set, else the
// OpenStreetMap tile server, which is fine for light development use under
// its usage policy (identify the client, cache tiles). HUD_TILE_URL and
// HUD_TILE_ATTRIBUTION point the fallback at another provider.
std::unique_ptr<hud::TileStore> makeTileStore(const hud::net::HttpFn& http, const std::string& key) {
  if (!key.empty()) {
    if (auto google = hud::makeGoogleTileStore(http, key)) return google;
    HUD_WARN("falling back to OpenStreetMap tiles");
  }
  hud::TileStore::Config cfg;
  cfg.urlTemplate = env("HUD_TILE_URL", "https://tile.openstreetmap.org/{z}/{x}/{y}.png");
  cfg.attribution = env("HUD_TILE_ATTRIBUTION", "(c) OpenStreetMap contributors");
  const std::string home = env("HOME", "/tmp");
  cfg.cacheDir = std::string(env("HUD_CACHE_DIR", (home + "/Library/Caches/quest-hud").c_str())) + "/tiles";
  return std::make_unique<hud::TileStore>(
      cfg, [http](const std::string& url) { return hud::net::httpGet(http, url); });
}

// Routing: Google Routes API with a key, else OSRM foot routing.
std::unique_ptr<hud::Navigator> makeNavigator(const hud::net::HttpFn& http, const std::string& key) {
  auto provider = key.empty() ? hud::makeOsrmRoutes(http) : hud::makeGoogleRoutes(http, key);
  return std::make_unique<hud::Navigator>(std::move(provider));
}

// A random device id for this run: prefixes every CoT uid the HUD sends.
std::string deviceUid() {
  std::random_device rd;
  char buf[16];
  std::snprintf(buf, sizeof buf, "HUD-%08x", static_cast<unsigned>(rd()));
  return buf;
}

// Reads commands from stdin on a background thread. Detached: getline
// blocks, and the process exits without waiting for it.
void startConsole(std::shared_ptr<hud::CommandQueue> queue) {
  std::thread([queue] {
    for (std::string line; std::getline(std::cin, line);) {
      if (line == "quit" || line == "exit") {
        gQuit = true;
        return;
      }
      if (auto c = hud::parseCommand(line)) queue->push(std::move(*c));
    }
  }).detach();
}
}  // namespace

int main() {
  std::signal(SIGINT, onSignal);
  std::signal(SIGTERM, onSignal);

  hud::PlatformServices services;
  const hud::net::HttpFn http = makeHttp();
  const std::string googleKey = env("GOOGLE_MAPS_API_KEY", "");
  services.position = makePosition();
  services.system = std::make_unique<hud::DesktopSystemStatus>();
  services.tiles = makeTileStore(http, googleKey);
  services.navigator = makeNavigator(http, googleKey);
  const std::string uid = deviceUid();
  services.spots = std::make_unique<hud::SpotStore>(uid);
  hud::TakMesh::Config tak;
  tak.self = {uid, env("HUD_CALLSIGN", "JARVIS")};
  services.tak = std::make_unique<hud::TakMesh>(tak, *services.spots);
  // HUD_CAMERA_IMAGE stands in for the passthrough camera (tools/camera_sim.py).
  if (const char* cam = std::getenv("HUD_CAMERA_IMAGE"); cam && *cam) {
    services.camera = std::make_unique<hud::ImageFileCamera>(cam, std::strtof(env("HUD_CAMERA_HFOV", "80"), nullptr));
  }
  services.radar = std::make_unique<hud::RadarSource>(std::atoi(env("HUD_RADAR_PORT", "47810")));
  // Drone bridge (tools/dji_sim.py, or the DJI bridge app on the controller's phone).
  services.drone = std::make_unique<hud::DroneLink>(std::atoi(env("HUD_DRONE_PORT", "47820")));
  // Radio: HUD_RADIO_TONE=1 transmits a test tone instead of the microphone
  // (no microphone permission needed); HUD_RADIO_AUDIO=0 opens no audio device.
  hud::Radio::Options radio;
  radio.audio = std::string(env("HUD_RADIO_AUDIO", "1")) != "0";
  radio.tone = std::string(env("HUD_RADIO_TONE", "0")) == "1";
  services.radio = std::make_unique<hud::Radio>(radio);
  if (const char* host = std::getenv("HUD_MUMBLE_HOST"); host && *host) {
    hud::MumbleClient::Config cfg;
    cfg.host = host;
    cfg.port = std::atoi(env("HUD_MUMBLE_PORT", "64738"));
    cfg.username = env("HUD_CALLSIGN", "JARVIS");
    cfg.channel = env("HUD_MUMBLE_CHANNEL", "");
    cfg.password = env("HUD_MUMBLE_PASSWORD", "");
    cfg.fingerprint = env("HUD_MUMBLE_FINGERPRINT", "");
    services.radio->connect(cfg);
  }
  services.commands = std::make_shared<hud::CommandQueue>();
  services.assetDir = HUD_ASSET_DIR;
  startConsole(services.commands);

  try {
    return hud::HudApplication(std::move(services)).run(gQuit);
  } catch (const std::exception& e) {
    HUD_ERROR("%s", e.what());
    return 1;
  }
}
