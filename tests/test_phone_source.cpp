#include <doctest/doctest.h>

#include <chrono>
#include <thread>

#include "core/command.h"
#include "nav/fused_source.h"
#include "nav/phone_source.h"

using namespace hud;

TEST_CASE("phone reports parse and reject bad input") {
  auto r = parsePhoneReport(R"({"lat":51.5,"lon":-0.12,"acc":4.5,"hdg":87})");
  REQUIRE(r);
  CHECK(r->lat == 51.5);
  CHECK(r->accuracy == doctest::Approx(4.5));
  REQUIRE(r->heading);
  CHECK(*r->heading == doctest::Approx(87));
  CHECK_FALSE(parsePhoneReport(R"({"lat":51.5,"lon":-0.12})")->heading);
  CHECK_FALSE(parsePhoneReport(R"({"lat":"x","lon":1})"));
  CHECK_FALSE(parsePhoneReport(R"({"lat":95,"lon":1})"));
  CHECK_FALSE(parsePhoneReport("garbage"));
}

TEST_CASE("phone fix goes stale when reports stop") {
  PhoneSource phone(0, 0.05f);  // no socket
  phone.update({}, 0.016f);
  CHECK_FALSE(phone.fix().valid);
  phone.receive(R"({"lat":1,"lon":2})");
  phone.update({}, 0.016f);
  CHECK(phone.fix().valid);
  std::this_thread::sleep_for(std::chrono::milliseconds(80));
  phone.update({}, 0.016f);
  CHECK_FALSE(phone.fix().valid);
}

TEST_CASE("fused source prefers a live phone fix, keeps head heading, calibrates north") {
  auto phone = std::make_unique<PhoneSource>(0, 10.0f);
  PhoneSource* p = phone.get();
  std::vector<std::unique_ptr<PositionSource>> ext;
  ext.push_back(std::move(phone));
  FusedSource fused(std::make_unique<ManualSource>(0, LatLon{10, 10}), std::move(ext));

  const Pose head{{}, quatFromYawPitch(0, 0)};
  fused.update(head, 0.016f);
  CHECK(fused.name() == "MANUAL");
  CHECK(fused.fix().latitude == doctest::Approx(10));

  p->receive(R"({"lat":1,"lon":2,"hdg":30})");
  fused.update(head, 0.016f);
  CHECK(fused.name() == "PHONE");
  CHECK(fused.fix().latitude == doctest::Approx(1));
  CHECK(fused.heading().trueDeg == doctest::Approx(0));  // still the head, not the phone

  CHECK(fused.handleCommand({"calibrate", {}}).find("north offset 30") == 0);
  fused.update(head, 0.016f);
  CHECK(fused.heading().trueDeg == doctest::Approx(30));
  CHECK(fused.handleCommand({"north", {"90"}}) == "north offset 90.0");
  CHECK(fused.handleCommand({"bogus", {}}).empty());
}
