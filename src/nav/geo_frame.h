#pragma once

#include "core/math.h"
#include "nav/position_source.h"
#include "nav/web_mercator.h"

namespace hud {

// Ties the XR world (metres, +Y up, -Z forward) to the earth for one frame:
// the head is at the current fix, and the heading source says which world
// direction is true north. Used to turn a pointing ray into a bearing, and a
// geographic point into a direction to draw it in view.
class GeoFrame {
 public:
  GeoFrame(const Pose& head, HeadingFix heading, GeoFix fix);

  bool valid() const { return valid_; }
  LatLon origin() const { return origin_; }
  const Pose& head() const { return head_; }

  // True bearing (degrees, 0..360) of a world-space direction.
  double trueBearing(Vec3 worldDir) const;
  // World-space unit direction for a true bearing and elevation (radians, up +).
  Vec3 worldDirection(double trueBearing, double elevation) const;
  // The point `range` metres from the head along the horizontal part of dir.
  LatLon project(Vec3 worldDir, double range) const;
  // Direction from the head to a point on the ground, assuming the ground is
  // eyeHeight below the eyes (so near spots appear below the horizon).
  Vec3 directionTo(LatLon p, float eyeHeight = 1.6f) const;

 private:
  Pose head_;
  LatLon origin_;
  float offsetDeg_ = 0;  // true heading minus world heading
  bool valid_ = false;
};

}  // namespace hud
