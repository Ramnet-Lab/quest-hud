#pragma once

#include <optional>
#include <string>

#include "drone/drone_camera.h"
#include "drone/drone_link.h"
#include "hud/input.h"
#include "spot/spot_store.h"

namespace hud {

// Tags spots from the drone's camera: a crosshair on the video picks a
// point, which is projected to the ground and added to the spot store (and
// so sent over TAK like any other spot). Frame thread only.
class DroneSpotter {
 public:
  DroneSpotter(DroneLink& link, SpotStore& store) : link_(link), store_(store) {}

  // Once per frame: snapshots the newest telemetry.
  void update();

  const DroneLink& link() const { return link_; }
  const std::optional<DroneTelemetry>& telemetry() const { return telemetry_; }
  bool live() const { return live_; }

  // Crosshair, -1..1 from the image centre (u right, v down).
  double u() const { return u_; }
  double v() const { return v_; }
  void setCrosshair(double u, double v);
  // Ground point under the crosshair, if it hits the ground.
  std::optional<GroundHit> target() const;

  // Adds a spot under the crosshair. Returns a reply for the user.
  std::string place(Affiliation affiliation);

  // While the drone view has focus: left stick moves the crosshair, the
  // trigger places a spot, A re-centres. Returns true when input was used.
  bool handleInput(const InputEvents& in, float dt, Affiliation affiliation);
  const std::string& message() const { return message_; }

 private:
  DroneLink& link_;
  SpotStore& store_;
  std::optional<DroneTelemetry> telemetry_;
  bool live_ = false;
  double u_ = 0, v_ = 0;
  std::string message_;
};

}  // namespace hud
