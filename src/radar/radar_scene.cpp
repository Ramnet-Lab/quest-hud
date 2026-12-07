#include "radar/radar_scene.h"

#include <algorithm>
#include <cmath>

namespace hud {
namespace {
float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float length(Vec3 v) { return std::sqrt(dot(v, v)); }
}  // namespace

Pose RadarScene::sensorPose(const Pose& head) const {
  return {head.position + rotate(head.orientation, config_.mount.position),
          head.orientation * config_.mount.orientation};
}

Vec3 RadarScene::toWorld(const Pose& sensor, Vec3 local) const {
  return sensor.position + rotate(sensor.orientation, sensorToHead(local));
}

void RadarScene::update(const Pose& head, float dt, std::optional<RadarFrame> frame) {
  // Own velocity from head motion, lightly smoothed against tracking jitter.
  if (lastHead_ && dt > 0) {
    const Vec3 v = (head.position - *lastHead_) * (1.0f / dt);
    const float k = std::min(1.0f, dt / 0.1f);
    velocity_ = velocity_ + (v - velocity_) * k;
  }
  lastHead_ = head.position;

  for (Point& p : points_) p.age += dt;
  for (Track& t : tracks_) t.age += dt;
  std::erase_if(points_, [&](const Point& p) { return p.age > config_.persist; });
  std::erase_if(tracks_, [&](const Track& t) { return t.age > config_.trackHold; });
  if (!frame) return;

  const Pose sensor = sensorPose(head);
  for (const RadarPoint& rp : frame->points) {
    const float r = length(rp.pos);
    if (r < 0.1f || r > config_.maxRange) continue;
    Point p;
    p.sensor = rp.pos;
    p.world = toWorld(sensor, rp.pos);
    // A static return seen while moving toward it closes at our speed along
    // the line of sight (negative Doppler); remove that part.
    const Vec3 los = (p.world - sensor.position) * (1.0f / r);
    p.motion = rp.doppler + dot(velocity_, los);
    p.moving = std::abs(p.motion) > config_.movingSpeed;
    points_.push_back(p);
  }

  tracks_.clear();
  for (const RadarTrack& rt : frame->tracks) {
    Track t;
    t.id = rt.id;
    t.sensor = rt.pos;
    t.sensorVel = rt.vel;
    t.world = toWorld(sensor, rt.pos);
    t.range = length(rt.pos);
    t.speed = length(rt.vel);
    if (t.range <= config_.maxRange) tracks_.push_back(t);
  }
}

}  // namespace hud
