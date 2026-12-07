#include "vision/gray_image.h"

namespace hud {

GrayImage toGray(const Image& in) {
  GrayImage g{in.width, in.height, {}};
  g.px.resize(static_cast<size_t>(in.width) * in.height);
  for (size_t i = 0; i < g.px.size(); ++i) {
    const uint8_t* p = &in.rgba[i * 4];
    g.px[i] = static_cast<uint8_t>((77 * p[0] + 150 * p[1] + 29 * p[2]) >> 8);  // Rec. 601 luma
  }
  return g;
}

}  // namespace hud
