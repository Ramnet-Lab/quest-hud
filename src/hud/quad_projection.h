#pragma once

#include "core/math.h"

namespace hud {

struct QuadHit {
  float x = 0, y = 0;  // canvas pixels; may lie outside the canvas
  bool front = false;  // false: the direction points away from the quad
};

// Where a ray from the eye along `dir` crosses a quad layer, in the quad's
// canvas pixels. Lets a head-following panel draw markers that stay on
// world directions. When the ray misses the quad's plane (target behind),
// x/y give the target's side relative to the canvas centre, for an edge
// arrow.
QuadHit projectToQuad(const Pose& eye, Vec3 dir, const Pose& quad, float widthM, float heightM, float widthPx,
                      float heightPx);

}  // namespace hud
