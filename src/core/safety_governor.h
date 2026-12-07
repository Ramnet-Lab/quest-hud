#pragma once

#include <optional>

#include "core/math.h"

namespace hud {

// Decides when the wearer is walking, from head motion. Hysteresis on both
// speed and time keeps it from flickering at a slow shuffle.
class SafetyGovernor {
 public:
  struct Config {
    float enterSpeed = 0.5f;   // m/s, horizontal
    float exitSpeed = 0.25f;
    float enterHold = 0.3f;    // seconds above enterSpeed before "moving"
    float exitHold = 1.5f;     // seconds below exitSpeed before "still"
    float speedTau = 0.2f;     // speed smoothing time constant
  };

  SafetyGovernor() = default;
  explicit SafetyGovernor(Config config) : config_(config) {}

  void update(Vec3 headPosition, float dt);

  bool moving() const { return override_.value_or(moving_); }
  float speed() const { return speed_; }

  // Forces the moving state (desktop testing); nullopt returns to sensing.
  void setOverride(std::optional<bool> forced) { override_ = forced; }
  std::optional<bool> override() const { return override_; }

  // Panic hide: everything off until toggled back.
  void toggleHidden() { hidden_ = !hidden_; }
  bool hidden() const { return hidden_; }

 private:
  Config config_;
  bool initialized_ = false;
  Vec3 last_;
  float speed_ = 0;
  float timer_ = 0;
  bool moving_ = false;
  bool hidden_ = false;
  std::optional<bool> override_;
};

}  // namespace hud
