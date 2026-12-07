#include "vision/image_file_camera.h"

#include <sys/stat.h>

#include <cmath>
#include <fstream>
#include <sstream>

#include "core/log.h"

namespace hud {

ImageFileCamera::ImageFileCamera(std::string path, float horizontalFovDeg)
    : path_(std::move(path)), hfov_(horizontalFovDeg) {}

void ImageFileCamera::reload() {
  const auto now = std::chrono::steady_clock::now();
  if (now < nextCheck_) return;
  nextCheck_ = now + std::chrono::milliseconds(500);
  struct stat st {};
  if (::stat(path_.c_str(), &st) != 0) return;
#ifdef __APPLE__
  const long long nsec = st.st_mtimespec.tv_nsec;
#else
  const long long nsec = st.st_mtim.tv_nsec;
#endif
  const long long mtime = static_cast<long long>(st.st_mtime) * 1000000000LL + nsec;
  if (mtime == mtime_) return;
  mtime_ = mtime;
  std::ifstream in(path_, std::ios::binary);
  std::stringstream bytes;
  bytes << in.rdbuf();
  if (auto img = decodeImage(bytes.str())) {
    image_ = toGray(*img);
    HUD_INFO("camera image %s: %dx%d", path_.c_str(), img->width, img->height);
  } else {
    HUD_WARN("camera image %s: cannot decode", path_.c_str());
  }
}

std::optional<CameraFrame> ImageFileCamera::latest(const Pose& head) {
  reload();
  if (!image_) return std::nullopt;
  CameraFrame f;
  f.image = *image_;
  f.cx = image_->width / 2.0f;
  f.cy = image_->height / 2.0f;
  f.fx = f.fy = f.cx / std::tan(hfov_ * 3.14159265f / 360.0f);
  f.pose = head;
  return f;
}

}  // namespace hud
