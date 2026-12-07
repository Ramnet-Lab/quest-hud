#include <doctest/doctest.h>

#include "spot/spot_store.h"
#include "tak/cot.h"
#include "tak/tak_mesh.h"
#include "tak/team.h"

using namespace hud;

namespace {

GeoFix fixAt(double lat, double lon) {
  GeoFix f;
  f.valid = true;
  f.latitude = lat;
  f.longitude = lon;
  return f;
}

}  // namespace

TEST_CASE("a TAK user's position report becomes a teammate, not a spot") {
  SpotStore store("HUD-a");
  TakMesh::Config cfg;
  cfg.self = {"HUD-a", "JARVIS"};
  TakMesh mesh(cfg, store);

  HeadingFix heading;
  heading.valid = true;
  heading.trueDeg = 45;
  const std::string pli = cot::encodeSelf({"ANDROID-1", "VIPER"}, fixAt(38.89, -77.03), heading, 1700000000, 30);
  auto ev = cot::decode(pli);
  REQUIRE(ev);
  CHECK(cot::isTeammate(*ev));
  CHECK(ev->group == "Cyan");
  REQUIRE(ev->course);

  mesh.receive(pli);
  mesh.update(GeoFix{}, HeadingFix{}, 1700000005);
  store.tick(1700000005);
  CHECK(store.all().empty());
  REQUIRE(mesh.team().members().size() == 1);
  const Teammate& t = mesh.team().members()[0];
  CHECK(t.callsign == "VIPER");
  CHECK(t.course.value() == doctest::Approx(45));
  CHECK(mesh.team().find("viper") == &t);

  // A newer report replaces it; long past stale it is dropped.
  mesh.receive(cot::encodeSelf({"ANDROID-1", "VIPER"}, fixAt(38.891, -77.03), heading, 1700000010, 30));
  mesh.update(GeoFix{}, HeadingFix{}, 1700000011);
  REQUIRE(mesh.team().members().size() == 1);
  CHECK(mesh.team().members()[0].pos.lat == doctest::Approx(38.891));
  mesh.update(GeoFix{}, HeadingFix{}, 1700000010 + 30 + 301);
  CHECK(mesh.team().members().empty());
}

TEST_CASE("GeoChat round-trips with an acknowledgement marker") {
  const std::string xml =
      cot::encodeChat({"HUD-a", "JARVIS"}, "ANDROID-1", "VIPER", "ACK S3 from JARVIS", 1700000000, "m1", "HUD-b.spot.3");
  CHECK(xml.find(R"(type="b-t-f")") != std::string::npos);
  CHECK(xml.find(R"(uid="GeoChat.HUD-a.ANDROID-1.m1")") != std::string::npos);
  auto ev = cot::decode(xml);
  REQUIRE(ev);
  REQUIRE(ev->chat);
  CHECK(ev->chat->text == "ACK S3 from JARVIS");
  CHECK(ev->chat->sender == "JARVIS");
  CHECK(ev->chat->toUid == "ANDROID-1");
  CHECK(ev->chat->ackUid == "HUD-b.spot.3");
  CHECK(ev->linkUid == "HUD-a");
  CHECK_FALSE(cot::isTeammate(*ev));
}

TEST_CASE("handoff between two HUDs: addressed spot, ring, acknowledgement") {
  // Two HUDs wired back to back through receive() (no sockets).
  SpotStore storeA("HUD-a"), storeB("HUD-b");
  TakMesh::Config ca, cb;
  ca.self = {"HUD-a", "ALPHA"};
  cb.self = {"HUD-b", "BRAVO"};
  TakMesh a(ca, storeA), b(cb, storeB);
  HeadingFix h;

  // Each hears the other's position.
  a.receive(cot::encodeSelf(cb.self, fixAt(38.89, -77.03), h, 1700000000, 30));
  b.receive(cot::encodeSelf(ca.self, fixAt(38.891, -77.03), h, 1700000000, 30));
  a.update(GeoFix{}, h, 1700000001);
  b.update(GeoFix{}, h, 1700000001);

  Spot s;
  s.pos = {38.9, -77.02};
  s.affiliation = Affiliation::Hostile;
  s.method = SpotMethod::Dialled;
  s.range = 400;
  const Spot& mine = storeA.add(s);

  // Mesh is off: handoff refuses. The wire format is what matters here, so
  // build the messages handoff() would send and deliver them to B.
  CHECK(a.handoff(mine, "BRAVO", 1700000002).rfind("error", 0) == 0);
  b.receive(cot::encodeSpot(mine, ca.self, 1700000002, 3600, {"BRAVO"}));
  b.update(GeoFix{}, h, 1700000003);
  storeB.tick(1700000003);
  REQUIRE(storeB.all().size() == 1);
  const Handoff* in = b.team().pendingIncoming();
  REQUIRE(in);
  CHECK(in->spotUid == mine.uid);
  CHECK(in->peerCallsign == "ALPHA");
  CHECK(in->peerUid == "HUD-a");

  // A spot addressed to someone else is not a handoff for B.
  Spot other = s;
  other.uid = "HUD-a.spot.99";
  b.receive(cot::encodeSpot(other, ca.self, 1700000004, 3600, {"CHARLIE"}));
  b.update(GeoFix{}, h, 1700000004);
  CHECK(b.team().handoffs().size() == 1);

  // B acknowledges (mesh off, so locally only), and A receives the ACK chat.
  CHECK(b.acknowledge(1700000005).rfind("ACK", 0) == 0);
  CHECK_FALSE(b.team().pendingIncoming());
  a.receive(cot::encodeChat(cb.self, "HUD-a", "ALPHA", "ACK S1 from BRAVO", 1700000005, "m1", mine.uid));
  a.update(GeoFix{}, h, 1700000006);
  REQUIRE(a.team().chat().size() == 1);
  CHECK(a.team().chat()[0].from == "BRAVO");

  // A chat for someone else is ignored; own echoes are ignored.
  a.receive(cot::encodeChat(cb.self, "HUD-c", "CHARLIE", "not for you", 1700000007, "m2"));
  a.receive(cot::encodeChat(ca.self, cot::kAllChat, cot::kAllChat, "echo", 1700000007, "m3"));
  a.receive(cot::encodeChat(cb.self, cot::kAllChat, cot::kAllChat, "to all", 1700000007, "m4"));
  a.update(GeoFix{}, h, 1700000008);
  REQUIRE(a.team().chat().size() == 2);
  CHECK(a.team().chat()[1].text == "to all");
}

TEST_CASE("team acks mark our outgoing handoff") {
  Team team;
  Handoff out;
  out.spotUid = "HUD-a.spot.1";
  out.label = "S1";
  out.peerCallsign = "BRAVO";
  team.addOutgoing(out);
  team.postAck("HUD-a.spot.1");
  team.tick(0);
  REQUIRE(team.handoffs().size() == 1);
  CHECK(team.handoffs()[0].acked);
  CHECK_FALSE(team.handoffs()[0].incoming);
}
