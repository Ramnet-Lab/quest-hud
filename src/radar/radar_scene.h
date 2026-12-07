#pragma once

#include <optional>
#include <vector>

#include "core/math.h"
#include "radar/radar_frame.h"

namespace hud {

// Radar returns placed in the XR world for display. The radar rides on the
// headset, so each frame is turned into world coordinates with the head pose
// at the time it arrives; a short persistence keeps the sparse point cloud
// readable. Walking makes everything in front appear to approach, so the
// expected Doppler of a static return (from the head's own velocity) is
// subtracted: what is left is real motion.
class RadarScene {
 public:
  struct Config {
    Pose mount;              // sensor pose in the head frame; identity = forward-facing at the eyes
    float persist = 0.35f;   // seconds a point stays after its frame
    float trackHold = 1.0f;  // seconds tracks survive without a new frame
    float movingSpeed = 0.35f;  // m/s of compensated Doppler that counts as moving
    float maxRange = 20.0f;     // metres
  };

  struct Point {
    Vec3 world;
    Vec3 sensor;          // as reported, for top-down views
    float motion = 0;     // Doppler after removing own motion, m/s
    bool moving = false;
    float age = 0;
  };

  struct Track {
    int id = 0;
    Vec3 world, sensor, sensorVel;
    float range = 0, speed = 0;
    float age = 0;
  };

  RadarScene() = default;
  explicit RadarScene(Config config) : config_(config) {}

  bool enabled = false;  // drawn in view only when on ("radar on")
  float range() const { return config_.maxRange; }
  void setRange(float metres) { config_.maxRange = metres; }

  // Frame thread, every frame. `frame` is a new radar frame or nullopt.
  void update(const Pose& head, float dt, std::optional<RadarFrame> frame);

  const std::vector<Point>& points() const { return points_; }
  const std::vector<Track>& tracks() const { return tracks_; }
  Vec3 headVelocity() const { return velocity_; }

 private:
  Pose sensorPose(const Pose& head) const;
  Vec3 toWorld(const Pose& sensor, Vec3 local) const;

  Config config_;
  std::vector<Point> points_;
  std::vector<Track> tracks_;
  std::optional<Vec3> lastHead_;
  Vec3 velocity_;
};

}  // namespace hud
