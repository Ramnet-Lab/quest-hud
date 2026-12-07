#pragma once

#include <cstdint>
#include <vector>

#include "core/image.h"

namespace hud {

// 8-bit luminance image, rows top to bottom.
struct GrayImage {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> px;

  uint8_t at(int x, int y) const { return px[static_cast<size_t>(y) * width + x]; }
};

GrayImage toGray(const Image& rgba);

}  // namespace hud
