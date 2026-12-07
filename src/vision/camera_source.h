#pragma once

#include <optional>

#include "core/math.h"
#include "vision/gray_image.h"

namespace hud {

// A camera image with what is needed to turn its pixels into world
// directions: pinhole intrinsics and the camera pose when it was taken
// (OpenXR convention: looking down -Z, +Y up).
struct CameraFrame {
  GrayImage image;
  float fx = 0, fy = 0, cx = 0, cy = 0;  // pixels
  Pose pose;
};

// World direction through pixel (u, v), and the pixel a world direction
// falls on (nullopt when behind the camera).
Vec3 pixelToWorld(const CameraFrame& f, float u, float v);
std::optional<std::pair<float, float>> worldToPixel(const CameraFrame& f, Vec3 dir);

// Where frames come from: the Quest passthrough cameras (Camera2, later) or
// a desktop stand-in.
class CameraSource {
 public:
  virtual ~CameraSource() = default;
  // The newest frame. `head` is the current head pose, for sources that
  // cannot report their own pose.
  virtual std::optional<CameraFrame> latest(const Pose& head) = 0;
};

}  // namespace hud
