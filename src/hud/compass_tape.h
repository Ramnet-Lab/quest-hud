#pragma once

#include <optional>
#include <string>
#include <vector>

namespace hud {

// Maps bearings onto a horizontal compass tape centred on the current heading.
// Pure geometry: the widget that draws it lives in widgets/compass_widget.cpp.
class CompassTape {
 public:
  struct Tick {
    float bearingDeg;  // 0..360
    float x;           // pixels from the tape's left edge
    bool major;
    std::string label; // empty for unlabelled ticks
  };

  CompassTape(float visibleSpanDeg, float widthPx) : span_(visibleSpanDeg), width_(widthPx) {}

  // Pixel x of a bearing from the tape's left edge, or nullopt if off-tape.
  std::optional<float> xFor(float bearingDeg, float headingDeg) const;

  // Ticks visible at this heading. Minor every 5 degrees, major every 15,
  // cardinal and intercardinal letters at multiples of 45.
  std::vector<Tick> ticks(float headingDeg) const;

  static std::string labelFor(int bearingDeg);

 private:
  float span_;
  float width_;
};

}  // namespace hud
