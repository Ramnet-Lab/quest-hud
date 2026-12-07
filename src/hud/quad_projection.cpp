#include "hud/quad_projection.h"

namespace hud {

QuadHit projectToQuad(const Pose& eye, Vec3 dir, const Pose& quad, float widthM, float heightM, float widthPx,
                      float heightPx) {
  const Quat inv{-quad.orientation.x, -quad.orientation.y, -quad.orientation.z, quad.orientation.w};
  const Vec3 o = rotate(inv, eye.position - quad.position);  // eye in quad space (+Z toward the viewer)
  const Vec3 d = rotate(inv, dir);
  QuadHit h;
  if (d.z < -1e-4f && o.z > 0) {
    const float t = -o.z / d.z;
    const Vec3 p = o + d * t;
    h.x = (p.x / widthM + 0.5f) * widthPx;
    h.y = (0.5f - p.y / heightM) * heightPx;
    h.front = true;
  } else {
    h.x = widthPx / 2 + d.x * widthPx * 10;
    h.y = heightPx / 2 - d.y * heightPx * 10;
  }
  return h;
}

}  // namespace hud
