#pragma once

#include <optional>
#include <string>

#include "core/math.h"
#include "hud/input.h"
#include "nav/geo_frame.h"
#include "spot/spot_store.h"
#include "vision/camera_source.h"

namespace hud {

// Measures distance along a world-space ray. The Quest implementation will
// read the environment depth map; until then there is none and every spot
// falls back to a dialled range or a bearing line.
class RangeFinder {
 public:
  virtual ~RangeFinder() = default;
  virtual std::optional<float> range(Vec3 origin, Vec3 dir) = 0;
};

// Tagging: point (controller ray, hand ray or gaze) and press to spot.
//   Range from depth:  the spot is placed at once.
//   No depth:          a pending spot appears along the bearing at a dialled
//                      range. Right stick dials it, trigger places it, A
//                      keeps it as a bearing line, B cancels.
// A bearing line from a second place that crosses an earlier line well
// replaces both with a triangulated spot.
//
// Stadiametric ranging: a pending spot shows brackets as tall as the target
// type (a standing person, 1.75 m) would look at the dialled range, so
// dialling until they touch head and feet gives the range. With a camera,
// tagging first measures the target's top and bottom edges in the image and
// sets the range from them; the brackets show the result to confirm.
class Spotter {
 public:
  struct Pending {
    LatLon observer;
    double bearing = 0;
    float range = 0;
    Vec3 origin, dir;  // the world ray, for drawing
    bool autoRanged = false;  // range measured from the camera image, not dialled since
    int pixels = 0;           // measured target height in image pixels
  };

  Spotter(SpotStore& store, RangeFinder* finder = nullptr, CameraSource* camera = nullptr)
      : store_(store), finder_(finder), camera_(camera) {}

  // Target size for stadiametric ranging: a preset (person, kneeling, head,
  // vehicle, car, door) or a height in metres.
  std::string setTarget(const std::string& name);
  float targetHeight() const { return targetHeight_; }
  const std::string& targetName() const { return targetName_; }
  // Angular height (radians) the target has at the pending range.
  float bracketAngle() const;
  // Measures the pending target in the camera image and sets the range.
  std::string autoRange();

  // Each frame: where the earth is and what is being pointed at (controller
  // or hand aim ray, else the gaze). A pending spot follows the ray.
  void track(const GeoFrame& geo, Vec3 aimOrigin, Vec3 aimDir);

  // Starts a spot along the current ray. range, when given, places it at
  // once (typed commands); otherwise the range finder is asked.
  std::string mark(std::optional<float> range = {});
  void dial(float stick, float dt);
  std::string setRange(float metres);
  std::string place();      // at the dialled range
  std::string placeLine();  // as a bearing line (or triangulated)
  void cancel() { pending_.reset(); }

  // Controller/hand input. Returns true when the spotter used the events.
  bool handleInput(const InputEvents& in, float dt);

  const std::optional<Pending>& pending() const { return pending_; }
  const std::optional<GeoFrame>& geo() const { return geo_; }
  // Result of the last controller action, for the HUD and the log.
  const std::string& message() const { return message_; }
  Affiliation affiliation = Affiliation::Hostile;  // for new spots
  bool useGaze = false;  // aim with the head instead of the controller or hand

  static constexpr float kDefaultRange = 100;
  static constexpr float kMinRange = 5, kMaxRange = 5000;
  static constexpr double kLineMaxAge = 15 * 60;  // seconds a line waits for its partner

 private:
  std::string placeAt(SpotMethod method, float range);

  SpotStore& store_;
  RangeFinder* finder_;
  CameraSource* camera_;
  float targetHeight_ = 1.75f;
  std::string targetName_ = "person";
  std::optional<GeoFrame> geo_;
  Vec3 aimOrigin_, aimDir_{0, 0, -1};
  std::optional<Pending> pending_;
  std::string message_;
};

}  // namespace hud
