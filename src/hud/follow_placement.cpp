#include "hud/follow_placement.h"

#include <cmath>

#include "core/geo.h"

namespace hud {
namespace {

float smoothingAlpha(float dt, float tau) { return tau <= 0 ? 1.0f : 1.0f - std::exp(-dt / tau); }

float wrapPi(float rad) {
  while (rad > kPi) rad -= 2 * kPi;
  while (rad <= -kPi) rad += 2 * kPi;
  return rad;
}

}  // namespace

void FollowPlacement::snap(const Pose& head) {
  const Vec3 f = forward(head);
  yaw_ = geo::yawFromForward(f);
  pitch_ = geo::pitchFromForward(f) * config_.pitchFollow;
  anchor_ = head.position;
  initialized_ = true;
}

Pose FollowPlacement::update(const Pose& head, float dt) {
  if (!initialized_) {
    snap(head);
    return compose();
  }

  const Vec3 f = forward(head);
  const float targetYaw = geo::yawFromForward(f);
  const float targetPitch = geo::pitchFromForward(f) * config_.pitchFollow;

  // Only the part of the yaw error outside the dead zone pulls the panel.
  const float deadZone = degToRad(config_.yawDeadZoneDeg);
  const float yawError = wrapPi(targetYaw - yaw_);
  const float excess = std::fabs(yawError) - deadZone;
  if (excess > 0) {
    yaw_ = wrapPi(yaw_ + std::copysign(excess, yawError) * smoothingAlpha(dt, config_.yawTau));
  }

  pitch_ += (targetPitch - pitch_) * smoothingAlpha(dt, config_.pitchTau);
  anchor_ = anchor_ + (head.position - anchor_) * smoothingAlpha(dt, config_.positionTau);
  return compose();
}

Pose FollowPlacement::compose() const {
  Pose p;
  p.orientation = quatFromYawPitch(yaw_, pitch_);
  p.position = anchor_ + rotate(p.orientation, {0, 0, -config_.distance});
  return p;
}

}  // namespace hud
