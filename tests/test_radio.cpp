#include <doctest/doctest.h>

#include "radio/mumble_protocol.h"
#include "radio/protobuf_wire.h"
#include "radio/radio.h"
#include "radio/radio_commands.h"

using namespace hud;

TEST_CASE("protobuf wire fields round-trip") {
  pb::Writer w;
  w.varint(1, 300);
  w.bytes(3, "VIPER");
  w.boolean(5, true);
  w.varint(2, uint64_t{1} << 40);
  pb::Reader r(w.data());
  auto a = r.next();
  REQUIRE(a);
  CHECK(a->number == 1);
  CHECK(a->value == 300);
  auto b = r.next();
  REQUIRE(b);
  CHECK(b->bytes == "VIPER");
  auto c = r.next();
  REQUIRE(c);
  CHECK(c->value == 1);
  auto d = r.next();
  REQUIRE(d);
  CHECK(d->value == (uint64_t{1} << 40));
  CHECK_FALSE(r.next());
  CHECK_FALSE(r.failed());

  const char badBytes[] = {0x1a, 0x09, (char)0x61, (char)0x62};
  pb::Reader bad(std::string_view(badBytes, 4));  // length past the end
  CHECK_FALSE(bad.next());
  CHECK(bad.failed());
}

TEST_CASE("Mumble varints round-trip at every size boundary") {
  for (uint64_t v : {0ull, 0x7Full, 0x80ull, 0x3FFFull, 0x4000ull, 0x1FFFFFull, 0x200000ull, 0xFFFFFFFull, 0x10000000ull,
                     0xFFFFFFFFull, 0x100000000ull}) {
    std::string s;
    mumble::putVarint(s, v);
    size_t pos = 0;
    const auto back = mumble::getVarint(s, pos);
    REQUIRE(back);
    CHECK(*back == v);
    CHECK(pos == s.size());
  }
  size_t pos = 0;
  CHECK_FALSE(mumble::getVarint(std::string_view("\xC0\x01", 2), pos));  // truncated
}

TEST_CASE("control messages frame, split and parse") {
  pb::Writer user;
  user.varint(1, 7);
  user.bytes(3, "VIPER");
  user.varint(5, 2);
  user.boolean(9, true);
  std::string stream = mumble::frame(mumble::Type::UserState, user.data()) +
                       mumble::frame(mumble::Type::Ping, mumble::pingBody(42));
  // Deliver it in two pieces: the second message is cut in half.
  std::string buffer = stream.substr(0, stream.size() - 3);
  auto first = mumble::unframe(buffer);
  REQUIRE(first.size() == 1);
  CHECK(first[0].type == mumble::Type::UserState);
  buffer += stream.substr(stream.size() - 3);
  auto second = mumble::unframe(buffer);
  REQUIRE(second.size() == 1);
  CHECK(second[0].type == mumble::Type::Ping);
  CHECK(buffer.empty());

  auto u = mumble::parseUserState(first[0].body);
  REQUIRE(u);
  CHECK(u->session == 7);
  CHECK(u->name == "VIPER");
  CHECK(u->channel == 2u);
  CHECK(u->selfMute == true);

  pb::Writer sync;
  sync.varint(1, 12);
  sync.bytes(3, "welcome");
  auto ss = mumble::parseServerSync(sync.data());
  REQUIRE(ss);
  CHECK(ss->session == 12);

  pb::Writer rej;
  rej.varint(1, 4);
  rej.bytes(2, "Wrong password");
  CHECK(mumble::parseReject(rej.data()).reason == "Wrong password");
}

TEST_CASE("legacy Opus voice packets") {
  const std::string opus(57, '\x5a');
  const std::string out = mumble::encodeVoice(1234, opus, true);
  CHECK((static_cast<uint8_t>(out[0]) >> 5) == 4);  // Opus
  CHECK((static_cast<uint8_t>(out[0]) & 0x1F) == 0);  // normal talking

  // What the server relays: the same, with the speaker's session after the header.
  std::string relayed(1, out[0]);
  mumble::putVarint(relayed, 33);
  relayed += out.substr(1);
  auto v = mumble::decodeVoice(relayed);
  REQUIRE(v);
  CHECK(v->session == 33);
  CHECK(v->sequence == 1234);
  CHECK(v->terminator);
  CHECK(v->opus == opus);

  CHECK_FALSE(mumble::decodeVoice(std::string("\x20\x01\x01", 3)));  // CELT: not supported
  CHECK_FALSE(mumble::decodeVoice(relayed.substr(0, relayed.size() - 10)));  // cut short
}

TEST_CASE("radio without a server reports its state") {
  Radio radio({.audio = false, .tone = true});
  Command c;
  c.verb = "radio";
  c.args = {"status"};
  CHECK(radioCommand(c, radio, "JARVIS").rfind("radio off", 0) == 0);
  c.args = {"ptt", "on"};
  CHECK(radioCommand(c, radio, "JARVIS") == "transmitting");
  CHECK(radio.transmitting());
  radio.setButton(true);
  c.args = {"ptt", "off"};
  radioCommand(c, radio, "JARVIS");
  CHECK(radio.transmitting());  // still held
  radio.setButton(false);
  CHECK_FALSE(radio.transmitting());
  c.args = {"connect"};
  CHECK(radioCommand(c, radio, "JARVIS").rfind("error", 0) == 0);
}
