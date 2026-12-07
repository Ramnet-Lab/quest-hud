#pragma once

#include <optional>

#include "vision/gray_image.h"

namespace hud {

// The vertical extent of the object under an aim point, for stadiametric
// ranging (range = known height / angular height).
//
// Each image row is classed as target or background by contrast: pixels in
// a strip about the target's width, centred on the aim, are compared with
// the background just left and right of the target in the same row. Rows
// are target while enough of the strip differs from both sides, so a person
// in mixed clothing still reads as one object, the gap between the legs
// does not end it, and a background that changes from top to bottom (sky,
// wall, ground) is followed row by row. From the aim row the extent grows up
// and down, bridging short gaps (a belt or neck that matches the backdrop).
struct ExtentConfig {
  int minContrast = 25;        // grey levels a target pixel differs from the background
  float minFill = 0.15f;       // fraction of the strip that must be target
  int minHeight = 6;           // pixels; smaller is too coarse to range
  float maxHalfWidth = 0.25f;  // of the image width
};

struct Extent {
  int top = 0, bottom = 0;     // inclusive rows
  int left = 0, right = 0;     // columns of the strip at the aim row
  int height() const { return bottom - top + 1; }
};

// nullopt when the aim is not on something distinct from its surroundings,
// or the object runs off the top or bottom of the image (it would range
// short).
std::optional<Extent> findTargetExtent(const GrayImage& img, int aimX, int aimY, const ExtentConfig& c = {});

}  // namespace hud
