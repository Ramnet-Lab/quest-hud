#include <doctest/doctest.h>

#include <cmath>
#include <random>

#include "nav/geo_frame.h"
#include "spot/spot_store.h"
#include "spot/spotter.h"
#include "vision/camera_source.h"
#include "vision/target_extent.h"

using namespace hud;

namespace {

void fillRect(GrayImage& img, int x0, int y0, int x1, int y1, uint8_t v) {
  for (int y = std::max(y0, 0); y <= std::min(y1, img.height - 1); ++y)
    for (int x = std::max(x0, 0); x <= std::min(x1, img.width - 1); ++x) img.px[y * img.width + x] = v;
}

// A standing person `heightPx` tall, feet at row `feet`, centred on column cx:
// light head, dark shirt, mid-grey trousers with a gap between the legs,
// over a background that brightens from top to bottom.
GrayImage personScene(int w, int h, int cx, int feet, int heightPx, int noise = 0) {
  GrayImage img{w, h, std::vector<uint8_t>(static_cast<size_t>(w) * h)};
  for (int y = 0; y < h; ++y) fillRect(img, 0, y, w - 1, y, static_cast<uint8_t>(120 + 60 * y / h));
  const int top = feet - heightPx + 1;
  const int headH = heightPx / 8, headW = std::max(heightPx / 16, 1);
  const int torsoW = std::max(heightPx / 8, 2);
  const int hip = top + heightPx * 52 / 100;
  const int legW = std::max(torsoW * 4 / 10, 1);
  fillRect(img, cx - headW, top, cx + headW, top + headH, 230);            // head
  fillRect(img, cx - torsoW, top + headH + 1, cx + torsoW, hip, 40);       // shirt
  fillRect(img, cx - torsoW, hip + 1, cx - torsoW + legW, feet, 70);       // left leg
  fillRect(img, cx + torsoW - legW, hip + 1, cx + torsoW, feet, 70);       // right leg
  if (noise > 0) {
    std::mt19937 rng(7);
    std::uniform_int_distribution<int> d(-noise, noise);
    for (auto& p : img.px) p = static_cast<uint8_t>(std::clamp(p + d(rng), 0, 255));
  }
  return img;
}

struct FakeCamera : CameraSource {
  GrayImage img;
  float fx;
  std::optional<CameraFrame> latest(const Pose& head) override {
    return CameraFrame{img, fx, fx, img.width / 2.0f, img.height / 2.0f, head};
  }
};

}  // namespace

TEST_CASE("findTargetExtent finds head and feet through mixed clothing and the leg gap") {
  const GrayImage img = personScene(640, 480, 320, 400, 200);
  const auto e = findTargetExtent(img, 320, 270);  // aim at the chest
  REQUIRE(e);
  CHECK(e->top == 201);
  CHECK(e->bottom == 400);
}

TEST_CASE("findTargetExtent copes with sensor noise") {
  const GrayImage img = personScene(640, 480, 300, 380, 120, 8);
  const auto e = findTargetExtent(img, 300, 300);
  REQUIRE(e);
  CHECK(std::abs(e->top - 261) <= 2);
  CHECK(std::abs(e->bottom - 380) <= 2);
}

TEST_CASE("findTargetExtent refuses background and cut-off targets") {
  const GrayImage img = personScene(640, 480, 320, 400, 200);
  CHECK_FALSE(findTargetExtent(img, 50, 100));                                    // sky
  CHECK_FALSE(findTargetExtent(personScene(640, 480, 320, 479, 300), 320, 300));  // feet out of frame
}

TEST_CASE("camera pixel and world direction round-trip") {
  CameraFrame f{GrayImage{640, 480, {}}, 500, 500, 320, 240, Pose{{}, quatFromYawPitch(0.3f, 0.1f)}};
  const Vec3 d = pixelToWorld(f, 100, 400);
  const auto px = worldToPixel(f, d);
  REQUIRE(px);
  CHECK(px->first == doctest::Approx(100).epsilon(1e-3));
  CHECK(px->second == doctest::Approx(400).epsilon(1e-3));
  CHECK_FALSE(worldToPixel(f, rotate(f.pose.orientation, {0, 0, 1})));
}

TEST_CASE("Spotter ranges a person from the camera image") {
  // 1.75 m tall at 120 m, camera focal length 1400 px: 1400 * 1.75 / 120 = 20.4 px.
  FakeCamera cam;
  cam.fx = 1400;
  cam.img = personScene(1280, 960, 640, 489, 20);
  SpotStore store("HUD-test");
  Spotter spotter(store, nullptr, &cam);
  const GeoFrame geo(Pose{}, HeadingFix{0, true}, GeoFix{51.5, -0.1, 5, true});
  spotter.track(geo, {}, pixelToWorld(CameraFrame{cam.img, 1400, 1400, 640, 480, Pose{}}, 640, 482));
  const std::string reply = spotter.mark();
  CHECK(reply.find("auto range") != std::string::npos);
  REQUIRE(spotter.pending());
  CHECK(spotter.pending()->autoRanged);
  CHECK(spotter.pending()->range == doctest::Approx(1400 * 1.75 / 20).epsilon(0.02));
  spotter.place();
  CHECK(store.all()[0].method == SpotMethod::Stadiametric);
}

TEST_CASE("Spotter targets and brackets") {
  SpotStore store("HUD-test");
  Spotter spotter(store);
  CHECK(spotter.setTarget("kneeling").find("kneeling") != std::string::npos);
  CHECK(spotter.targetHeight() == doctest::Approx(1.1f));
  CHECK(spotter.setTarget("2.4").find("2.4") != std::string::npos);
  CHECK(spotter.setTarget("banana").rfind("error", 0) == 0);
  spotter.setTarget("person");
  spotter.track(GeoFrame(Pose{}, HeadingFix{0, true}, GeoFix{51.5, -0.1, 5, true}), {}, {0, 0, -1});
  spotter.mark();
  spotter.setRange(175);
  CHECK(spotter.bracketAngle() == doctest::Approx(0.01).epsilon(1e-3));  // 1.75 m at 175 m = 10 mrad
}
