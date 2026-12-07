#pragma once

#include <string>
#include <string_view>

#include "core/command.h"
#include "core/math.h"

namespace hud {

struct GeoFix {
  double latitude = 0;
  double longitude = 0;
  float accuracyMeters = -1;
  bool valid = false;
};

struct HeadingFix {
  float trueDeg = 0;  // clockwise from true north, 0..360
  bool valid = false;
};

// Where position and true heading come from. Implementations: manual
// calibration (desktop + fallback), phone companion, BLE GPS puck. The HUD
// only ever talks to this interface, so a new source plugs straight in.
class PositionSource {
 public:
  virtual ~PositionSource() = default;

  virtual std::string_view name() const = 0;  // short badge text, e.g. "MANUAL"

  // Called once per frame with the head pose in the app's world space.
  virtual void update(const Pose& head, float dt) = 0;

  virtual GeoFix fix() const = 0;
  virtual HeadingFix heading() const = 0;

  // "nav <verb> ..." commands for this source. Empty reply: not understood.
  virtual std::string handleCommand(const Command&) { return {}; }
};

}  // namespace hud
