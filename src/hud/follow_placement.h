#pragma once

#include "core/math.h"

namespace hud {

// Places a head-referenced panel that trails the head with a slight lag
// instead of being glued to it. Small head motions inside the yaw dead zone
// leave the panel still, which reads as calmer and is easier on the eyes.
class FollowPlacement {
 public:
  struct Config {
    float distance = 1.15f;      // metres in front of the head
    float yawTau = 0.25f;        // smoothing time constants, seconds
    float pitchTau = 0.35f;
    float positionTau = 0.12f;
    float pitchFollow = 0.6f;    // fraction of head pitch the panel follows
    float yawDeadZoneDeg = 6.0f;
  };

  FollowPlacement() = default;
  explicit FollowPlacement(Config config) : config_(config) {}

  // Returns the panel pose for this frame. dt in seconds.
  Pose update(const Pose& head, float dt);

  // Jump straight to the target, e.g. on the first frame or after a recenter.
  void snap(const Pose& head);

  const Config& config() const { return config_; }

 private:
  Pose compose() const;

  Config config_;
  bool initialized_ = false;
  float yaw_ = 0;    // radians
  float pitch_ = 0;  // radians
  Vec3 anchor_;      // smoothed head position
};

}  // namespace hud
