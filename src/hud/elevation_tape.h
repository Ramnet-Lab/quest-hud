#pragma once

#include <optional>
#include <string>
#include <vector>

namespace hud {

// Maps elevation angles onto a vertical tape centred on the current head
// pitch: up is positive, the horizon is 0. The vertical counterpart of
// CompassTape; the widget that draws it is widgets/elevation_widget.cpp.
class ElevationTape {
 public:
  struct Tick {
    int elevationDeg;   // -90..90
    float y;            // pixels from the tape's top edge
    bool major;         // every 10 degrees
    std::string label;  // "+20", "0", "-10"; empty on minor ticks
  };

  ElevationTape(float visibleSpanDeg, float heightPx) : span_(visibleSpanDeg), height_(heightPx) {}

  // Pixel y of an elevation from the tape's top edge, or nullopt if off-tape.
  std::optional<float> yFor(float elevationDeg, float pitchDeg) const;

  // Ticks visible at this pitch: minor every 5 degrees, labelled every 10.
  std::vector<Tick> ticks(float pitchDeg) const;

  static std::string labelFor(int elevationDeg);

 private:
  float span_;
  float height_;
};

}  // namespace hud
