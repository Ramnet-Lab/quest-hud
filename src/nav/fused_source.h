#pragma once

#include <memory>
#include <vector>

#include "nav/manual_source.h"

namespace hud {

// What the HUD actually reads. Position comes from the first external
// source with a live fix (phone companion, BLE GPS puck...), falling back to
// the manual source. Heading always comes from head tracking via the manual
// source, because external headings describe the phone, not your head; an
// external heading is only used to calibrate north ("nav calibrate").
class FusedSource final : public PositionSource {
 public:
  FusedSource(std::unique_ptr<ManualSource> manual,
              std::vector<std::unique_ptr<PositionSource>> external);

  std::string_view name() const override;
  void update(const Pose& head, float dt) override;
  GeoFix fix() const override;
  HeadingFix heading() const override { return manual_->heading(); }

  // nav north <deg> | nav calibrate | nav sources
  std::string handleCommand(const Command& c) override;

 private:
  const PositionSource* active() const;  // external source with a fix, or null

  std::unique_ptr<ManualSource> manual_;
  std::vector<std::unique_ptr<PositionSource>> external_;
};

}  // namespace hud
