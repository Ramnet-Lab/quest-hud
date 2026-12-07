#include "vision/target_extent.h"

#include <algorithm>
#include <cstdlib>

namespace hud {
namespace {

// Mean of a row segment, clamped to the image; -1 when empty.
float rowMean(const GrayImage& img, int y, int x0, int x1) {
  x0 = std::max(x0, 0);
  x1 = std::min(x1, img.width - 1);
  if (x1 < x0) return -1;
  int sum = 0;
  for (int x = x0; x <= x1; ++x) sum += img.at(x, y);
  return static_cast<float>(sum) / (x1 - x0 + 1);
}

}  // namespace

std::optional<Extent> findTargetExtent(const GrayImage& img, int ax, int ay, const ExtentConfig& c) {
  if (img.width < 8 || img.height < 8 || ax < 1 || ay < 1 || ax >= img.width - 1 || ay >= img.height - 1) {
    return std::nullopt;
  }

  // Width of the target at the aim row: walk out until the brightness
  // departs from the aim pixel's (3-pixel average against noise).
  auto px3 = [&](int x, int y) { return (img.at(x - 1, y) + img.at(x, y) + img.at(x + 1, y)) / 3; };
  const int aim = px3(ax, ay);
  const int maxHalf = static_cast<int>(img.width * c.maxHalfWidth);
  int l = ax, r = ax;
  while (l > 1 && ax - l < maxHalf && std::abs(px3(l - 1, ay) - aim) < c.minContrast) --l;
  while (r < img.width - 2 && r - ax < maxHalf && std::abs(px3(r + 1, ay) - aim) < c.minContrast) ++r;
  if (ax - l >= maxHalf || r - ax >= maxHalf) return std::nullopt;  // no edge: aim is on background
  const int half = std::max((r - l + 1) / 2, 2);
  const int centre = (l + r) / 2;

  // Strip over the target, background bands just outside it on each side.
  const int s0 = centre - half, s1 = centre + half;
  const int band = std::max(half / 2, 2);
  const int gap = std::max(half / 3, 2);
  auto isTarget = [&](int y) {
    const float bl = rowMean(img, y, s0 - gap - band, s0 - gap - 1);
    const float br = rowMean(img, y, s1 + gap + 1, s1 + gap + band);
    if (bl < 0 && br < 0) return false;
    int hits = 0;
    for (int x = std::max(s0, 0); x <= std::min(s1, img.width - 1); ++x) {
      const int v = img.at(x, y);
      const bool offLeft = bl < 0 || std::abs(v - bl) > c.minContrast;
      const bool offRight = br < 0 || std::abs(v - br) > c.minContrast;
      if (offLeft && offRight) ++hits;
    }
    return hits >= c.minFill * (s1 - s0 + 1);
  };
  if (!isTarget(ay)) return std::nullopt;

  const int maxGap = std::max(2, half / 3);
  auto grow = [&](int step) {
    int last = ay, misses = 0;
    for (int y = ay + step; y >= 0 && y < img.height; y += step) {
      if (isTarget(y)) {
        last = y;
        misses = 0;
      } else if (++misses > maxGap) {
        break;
      }
    }
    return last;
  };
  Extent e{grow(-1), grow(+1), s0, s1};
  if (e.top <= 0 || e.bottom >= img.height - 1) return std::nullopt;  // cut off by the frame
  if (e.height() < c.minHeight) return std::nullopt;
  return e;
}

}  // namespace hud
