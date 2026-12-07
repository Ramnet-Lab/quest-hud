#pragma once

#include <chrono>
#include <optional>
#include <string>

#include "vision/camera_source.h"

namespace hud {

// Desktop stand-in for the passthrough camera: a PNG or JPEG on disk taken
// to be what the headset sees straight ahead (camera pose = head pose). The
// file is re-read when it changes, so tools/camera_sim.py can render scenes.
class ImageFileCamera final : public CameraSource {
 public:
  ImageFileCamera(std::string path, float horizontalFovDeg);
  std::optional<CameraFrame> latest(const Pose& head) override;

 private:
  void reload();

  std::string path_;
  float hfov_;
  std::optional<GrayImage> image_;
  long long mtime_ = -1;
  std::chrono::steady_clock::time_point nextCheck_{};
};

}  // namespace hud
