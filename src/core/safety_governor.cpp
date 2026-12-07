#include "core/safety_governor.h"

#include <cmath>

namespace hud {

void SafetyGovernor::update(Vec3 head, float dt) {
  if (!initialized_ || dt <= 0) {
    last_ = head;
    initialized_ = true;
    return;
  }

  const float dx = head.x - last_.x;
  const float dz = head.z - last_.z;
  last_ = head;
  const float instant = std::sqrt(dx * dx + dz * dz) / dt;
  speed_ += (instant - speed_) * (1.0f - std::exp(-dt / config_.speedTau));

  // Count time spent past the threshold that would flip the current state.
  const bool pastThreshold = moving_ ? speed_ < config_.exitSpeed : speed_ > config_.enterSpeed;
  timer_ = pastThreshold ? timer_ + dt : 0.0f;
  if (timer_ >= (moving_ ? config_.exitHold : config_.enterHold)) {
    moving_ = !moving_;
    timer_ = 0;
  }
}

}  // namespace hud
