#pragma once

#include <optional>

#include "nav/position_source.h"
#include "nav/web_mercator.h"

namespace hud {

// Fallback source with no sensors of its own. Heading is head tracking plus
// a user-set north offset (the true bearing of world -Z). Position, when a
// start point is given, is that point moved by how far the head has walked
// in tracking space, which also makes walking in the simulator move the map.
class ManualSource final : public PositionSource {
 public:
  explicit ManualSource(float northOffsetDeg = 0, std::optional<LatLon> start = {})
      : northOffsetDeg_(northOffsetDeg), start_(start) {}

  std::string_view name() const override { return "MANUAL"; }
  void update(const Pose& head, float dt) override;
  GeoFix fix() const override { return fix_; }
  HeadingFix heading() const override { return heading_; }

  void setNorthOffset(float deg) { northOffsetDeg_ = deg; }
  float northOffset() const { return northOffsetDeg_; }

 private:
  float northOffsetDeg_;
  std::optional<LatLon> start_;
  GeoFix fix_;
  HeadingFix heading_;
};

}  // namespace hud
