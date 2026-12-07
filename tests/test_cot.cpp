#include <doctest/doctest.h>

#include "spot/spot_store.h"
#include "tak/cot.h"
#include "tak/tak_mesh.h"

using namespace hud;

namespace {
const cot::Self kSelf{"HUD-abc", "JARVIS"};
constexpr std::time_t kNow = 1796657400;  // 2026-12-07 15:30:00 UTC

Spot sampleSpot() {
  Spot s;
  s.uid = "HUD-abc.spot.3";
  s.label = "S3";
  s.pos = {38.8895, -77.0352};
  s.range = 120;
  s.method = SpotMethod::Dialled;
  s.affiliation = Affiliation::Hostile;
  s.salute = {"3 pax", "dig in <north> & east", "", "rifles"};
  s.time = kNow;
  return s;
}
}  // namespace

TEST_CASE("CoT time round-trips") {
  CHECK(cot::formatTime(kNow) == "2026-12-07T15:30:00.000Z");
  CHECK(cot::parseTime("2026-12-07T15:30:00.000Z") == kNow);
  CHECK(cot::parseTime("2026-12-07T15:30:00Z") == kNow);
  CHECK_FALSE(cot::parseTime("yesterday"));
}

TEST_CASE("SALUTE remarks carry grid and DTG and parse back") {
  const std::string r = cot::saluteRemarks(sampleSpot());
  CHECK(r.find("L: 18S UJ 23486 06483") != std::string::npos);
  CHECK(r.find("T: 071530ZDEC26") != std::string::npos);
  CHECK(r.find("U: -") != std::string::npos);
  const Salute s = cot::parseSalute(r);
  CHECK(s.size == "3 pax");
  CHECK(s.activity == "dig in <north> & east");
  CHECK(s.unit.empty());
  CHECK(s.equipment == "rifles");
}

TEST_CASE("a spot encodes as a hostile CoT event and decodes back") {
  const std::string xml = cot::encodeSpot(sampleSpot(), kSelf, kNow, 3600);
  CHECK(xml.find("type=\"a-h-G\"") != std::string::npos);
  CHECK(xml.find("how=\"h-e\"") != std::string::npos);
  CHECK(xml.find("&lt;north&gt; &amp; east") != std::string::npos);  // escaped
  const auto ev = cot::decode(xml);
  REQUIRE(ev);
  CHECK(ev->uid == "HUD-abc.spot.3");
  CHECK(ev->callsign == "JARVIS.S3");
  CHECK(ev->stale == kNow + 3600);
  const auto spot = cot::toSpot(*ev);
  REQUIRE(spot);
  CHECK(spot->affiliation == Affiliation::Hostile);
  CHECK(spot->pos.lat == doctest::Approx(38.8895));
  CHECK(spot->pos.lon == doctest::Approx(-77.0352));
  CHECK(spot->salute.equipment == "rifles");
  CHECK(spot->remote);
}

TEST_CASE("own position report and delete events") {
  const std::string pli = cot::encodeSelf(kSelf, GeoFix{51.5, -0.1, 8, true}, HeadingFix{45, true}, kNow, 30);
  const auto ev = cot::decode(pli);
  REQUIRE(ev);
  CHECK(ev->type == "a-f-G-U-C");
  CHECK(ev->callsign == "JARVIS");
  CHECK(cot::toSpot(*ev)->affiliation == Affiliation::Friend);

  const auto del = cot::decode(cot::encodeDelete("HUD-abc.spot.3", kSelf, kNow));
  REQUIRE(del);
  CHECK(del->deleteUid == "HUD-abc.spot.3");
  CHECK_FALSE(cot::toSpot(*del));
}

TEST_CASE("decode rejects junk") {
  CHECK_FALSE(cot::decode("not xml"));
  CHECK_FALSE(cot::decode("<event/>"));
}

TEST_CASE("TakMesh posts other users' events and ignores its own") {
  SpotStore store("HUD-abc");
  TakMesh mesh({kSelf}, store);
  mesh.receive(cot::encodeSpot(sampleSpot(), kSelf, kNow, 3600));  // our own echo
  Spot other = sampleSpot();
  other.uid = "ANDROID-9.marker";
  mesh.receive(cot::encodeSpot(other, cot::Self{"ANDROID-9", "VIPER"}, kNow, 3600));
  store.tick(kNow);
  REQUIRE(store.all().size() == 1);
  CHECK(store.all()[0].uid == "ANDROID-9.marker");
  CHECK(store.all()[0].label == "VIPER.S3");

  mesh.receive(cot::encodeDelete("ANDROID-9.marker", cot::Self{"ANDROID-9", "VIPER"}, kNow));
  store.tick(kNow);
  CHECK(store.all().empty());
}
