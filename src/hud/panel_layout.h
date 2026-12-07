#pragma once

#include "core/math.h"

namespace hud {

// Where the main and picture-in-picture panels sit relative to the HUD
// frame. Distances in metres, in the frame panel's local axes.
struct PanelLayout {
  Vec3 mainOffset{0.0f, 0.0f, -0.3f};     // behind the frame, centred
  Vec3 pipOffset{0.45f, -0.24f, 0.05f};   // lower right, slightly nearer
  Vec3 pipMovingOffset{0.56f, -0.30f, 0.05f};
  float pipMovingScale = 0.7f;
};

inline Pose offsetPose(const Pose& base, Vec3 local) {
  return {base.position + rotate(base.orientation, local), base.orientation};
}

}  // namespace hud
