#pragma once

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "core/math.h"

namespace hud {

// One frame from a millimetre-wave radar, as the Raspberry Pi bridge (or
// tools/radar_sim.py) sends it. Coordinates are in the sensor's frame, the
// convention TI's mmWave SDK uses: x right, y forward along the boresight,
// z up, metres. Doppler is radial speed, m/s, positive moving away.
//
// Wire format: one UDP datagram holding a JSON object,
//   {"seq": 12,
//    "pts": [[x, y, z, doppler, snr], ...],
//    "trk": [[id, x, y, z, vx, vy, vz], ...]}      // trk optional
struct RadarPoint {
  Vec3 pos;
  float doppler = 0;
  float snr = 0;  // dB
};

struct RadarTrack {
  int id = 0;
  Vec3 pos, vel;
};

struct RadarFrame {
  uint32_t seq = 0;
  std::vector<RadarPoint> points;
  std::vector<RadarTrack> tracks;
};

std::optional<RadarFrame> parseRadarFrame(std::string_view datagram);

// Sensor frame (x right, y forward, z up) to OpenXR head frame (x right,
// y up, -z forward), for a radar mounted on the headset facing forward.
inline Vec3 sensorToHead(Vec3 s) { return {s.x, s.z, -s.y}; }

}  // namespace hud
