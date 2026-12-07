#pragma once

#include <string>

#include "core/math.h"
#include "platform/system_status.h"

struct ImFont;

namespace hud {

class AppHost;
class Navigator;
class PositionSource;
class SpotStore;
class Spotter;
class RadarScene;
class DroneSpotter;
class Team;
class Radio;
class TextureSource;
class TileStore;

struct HudFonts {
  ImFont* body = nullptr;   // labels, readouts
  ImFont* large = nullptr;  // heading, clock
};

struct FrameInfo {
  float dt = 0;
  float fps = 0;
  std::string sessionState;
};

struct SafetyInfo {
  bool moving = false;
  bool forced = false;  // moving state set by command, not sensed
  float speed = 0;      // m/s
};

// Read-only view of the world handed to every widget and app each frame.
// Modules get what they need from here and never reach into the engine.
struct HudContext {
  const PositionSource* position = nullptr;
  const AppHost* apps = nullptr;
  Pose head;               // head pose in world space this frame
  bool headValid = false;
  DeviceStatus device;
  FrameInfo frame;
  SafetyInfo safety;
  HudFonts fonts;  // fonts of the surface currently being drawn
  TextureSource* textures = nullptr;  // textures of the surface currently being drawn
  TileStore* tiles = nullptr;         // map tiles; null when no tile source is set up
  Navigator* nav = nullptr;           // routing and guidance; null when not set up
  const SpotStore* spots = nullptr;   // own and TAK spots; null when not set up
  const Spotter* spotter = nullptr;
  const Radio* radio = nullptr;         // Mumble push-to-talk radio; null when not set up
  const Team* team = nullptr;           // teammates, chat, handoffs from TAK; null when not set up
  const DroneSpotter* drone = nullptr;  // drone link and its crosshair; null when not set up
  const RadarScene* radar = nullptr;  // radar returns in the world; null when not set up   // pending spot and the frame's geo reference
};

}  // namespace hud
