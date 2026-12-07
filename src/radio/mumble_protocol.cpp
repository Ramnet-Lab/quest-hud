#include "radio/mumble_protocol.h"

#include "radio/protobuf_wire.h"

namespace hud::mumble {
namespace {

constexpr uint8_t kOpus = 4;  // voice packet type, upper three bits of the header
constexpr size_t kMaxMessage = 8 * 1024 * 1024;

uint32_t be32(const std::string& s, size_t at) {
  return (static_cast<uint32_t>(static_cast<uint8_t>(s[at])) << 24) |
         (static_cast<uint32_t>(static_cast<uint8_t>(s[at + 1])) << 16) |
         (static_cast<uint32_t>(static_cast<uint8_t>(s[at + 2])) << 8) | static_cast<uint8_t>(s[at + 3]);
}

}  // namespace

std::string frame(Type type, std::string_view body) {
  std::string out;
  const auto t = static_cast<uint16_t>(type);
  out.push_back(static_cast<char>(t >> 8));
  out.push_back(static_cast<char>(t & 0xFF));
  const auto n = static_cast<uint32_t>(body.size());
  for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<char>((n >> shift) & 0xFF));
  out.append(body);
  return out;
}

std::vector<Message> unframe(std::string& buffer) {
  std::vector<Message> out;
  size_t pos = 0;
  while (buffer.size() - pos >= 6) {
    const auto type = static_cast<uint16_t>((static_cast<uint8_t>(buffer[pos]) << 8) | static_cast<uint8_t>(buffer[pos + 1]));
    const uint32_t len = be32(buffer, pos + 2);
    if (len > kMaxMessage) {  // corrupt stream: drop it all
      buffer.clear();
      return out;
    }
    if (buffer.size() - pos - 6 < len) break;
    out.push_back({static_cast<Type>(type), buffer.substr(pos + 6, len)});
    pos += 6 + len;
  }
  buffer.erase(0, pos);
  return out;
}

std::string versionBody(const std::string& release, const std::string& os) {
  pb::Writer w;
  w.varint(1, (1u << 16) | (4u << 8));                        // version_v1: 1.4.0
  w.bytes(2, release);
  w.bytes(3, os);
  w.varint(5, (uint64_t{1} << 48) | (uint64_t{4} << 32));     // version_v2: 1.4.0
  return w.data();
}

std::string authenticateBody(const std::string& username, const std::string& password) {
  pb::Writer w;
  w.bytes(1, username);
  if (!password.empty()) w.bytes(2, password);
  w.boolean(5, true);  // we speak Opus
  return w.data();
}

std::string pingBody(uint64_t timestamp) {
  pb::Writer w;
  w.varint(1, timestamp);
  return w.data();
}

std::string joinChannelBody(uint32_t session, uint32_t channel) {
  pb::Writer w;
  w.varint(1, session);
  w.varint(5, channel);
  return w.data();
}

std::string textMessageBody(uint32_t channel, const std::string& text) {
  pb::Writer w;
  w.varint(3, channel);
  w.bytes(5, text);
  return w.data();
}

std::optional<ServerSync> parseServerSync(std::string_view body) {
  ServerSync s;
  pb::Reader r(body);
  bool haveSession = false;
  while (auto f = r.next()) {
    if (f->number == 1) {
      s.session = static_cast<uint32_t>(f->value);
      haveSession = true;
    } else if (f->number == 3) {
      s.welcome = std::string(f->bytes);
    }
  }
  if (r.failed() || !haveSession) return std::nullopt;
  return s;
}

std::optional<ChannelState> parseChannelState(std::string_view body) {
  ChannelState c;
  pb::Reader r(body);
  bool haveId = false;
  while (auto f = r.next()) {
    if (f->number == 1) {
      c.id = static_cast<uint32_t>(f->value);
      haveId = true;
    } else if (f->number == 2) {
      c.parent = static_cast<uint32_t>(f->value);
    } else if (f->number == 3) {
      c.name = std::string(f->bytes);
    }
  }
  if (r.failed() || !haveId) return std::nullopt;
  return c;
}

std::optional<UserState> parseUserState(std::string_view body) {
  UserState u;
  pb::Reader r(body);
  bool haveSession = false;
  while (auto f = r.next()) {
    switch (f->number) {
      case 1: u.session = static_cast<uint32_t>(f->value); haveSession = true; break;
      case 3: u.name = std::string(f->bytes); break;
      case 5: u.channel = static_cast<uint32_t>(f->value); break;
      case 6: u.mute = f->value != 0; break;
      case 7: u.deaf = f->value != 0; break;
      case 9: u.selfMute = f->value != 0; break;
      case 10: u.selfDeaf = f->value != 0; break;
      default: break;
    }
  }
  if (r.failed() || !haveSession) return std::nullopt;
  return u;
}

std::optional<uint32_t> parseUserRemove(std::string_view body) {
  pb::Reader r(body);
  while (auto f = r.next()) {
    if (f->number == 1) return static_cast<uint32_t>(f->value);
  }
  return std::nullopt;
}

std::optional<uint32_t> parseChannelRemove(std::string_view body) { return parseUserRemove(body); }

Reject parseReject(std::string_view body) {
  Reject rej;
  pb::Reader r(body);
  while (auto f = r.next()) {
    if (f->number == 1) rej.type = static_cast<uint32_t>(f->value);
    else if (f->number == 2) rej.reason = std::string(f->bytes);
  }
  return rej;
}

std::optional<TextMessage> parseTextMessage(std::string_view body) {
  TextMessage t;
  pb::Reader r(body);
  while (auto f = r.next()) {
    if (f->number == 1) t.actor = static_cast<uint32_t>(f->value);
    else if (f->number == 5) t.message = std::string(f->bytes);
  }
  if (r.failed()) return std::nullopt;
  return t;
}

void putVarint(std::string& out, uint64_t v) {
  auto byte = [&](uint64_t b) { out.push_back(static_cast<char>(b & 0xFF)); };
  if (v < 0x80) {
    byte(v);
  } else if (v < 0x4000) {
    byte((v >> 8) | 0x80);
    byte(v);
  } else if (v < 0x200000) {
    byte((v >> 16) | 0xC0);
    byte(v >> 8);
    byte(v);
  } else if (v < 0x10000000) {
    byte((v >> 24) | 0xE0);
    byte(v >> 16);
    byte(v >> 8);
    byte(v);
  } else if (v <= 0xFFFFFFFFull) {
    byte(0xF0);
    for (int s = 24; s >= 0; s -= 8) byte(v >> s);
  } else {
    byte(0xF4);
    for (int s = 56; s >= 0; s -= 8) byte(v >> s);
  }
}

std::optional<uint64_t> getVarint(std::string_view in, size_t& pos) {
  auto at = [&](size_t i) -> uint64_t { return static_cast<uint8_t>(in[pos + i]); };
  if (pos >= in.size()) return std::nullopt;
  const uint64_t b = at(0);
  auto need = [&](size_t n) { return in.size() - pos >= n; };
  uint64_t v;
  if ((b & 0x80) == 0) {
    v = b & 0x7F;
    pos += 1;
  } else if ((b & 0xC0) == 0x80) {
    if (!need(2)) return std::nullopt;
    v = ((b & 0x3F) << 8) | at(1);
    pos += 2;
  } else if ((b & 0xE0) == 0xC0) {
    if (!need(3)) return std::nullopt;
    v = ((b & 0x1F) << 16) | (at(1) << 8) | at(2);
    pos += 3;
  } else if ((b & 0xF0) == 0xE0) {
    if (!need(4)) return std::nullopt;
    v = ((b & 0x0F) << 24) | (at(1) << 16) | (at(2) << 8) | at(3);
    pos += 4;
  } else if ((b & 0xFC) == 0xF0) {
    if (!need(5)) return std::nullopt;
    v = (at(1) << 24) | (at(2) << 16) | (at(3) << 8) | at(4);
    pos += 5;
  } else if ((b & 0xFC) == 0xF4) {
    if (!need(9)) return std::nullopt;
    v = 0;
    for (size_t i = 1; i <= 8; ++i) v = (v << 8) | at(i);
    pos += 9;
  } else {
    return std::nullopt;  // negative forms: not used for voice fields
  }
  return v;
}

std::string encodeVoice(uint64_t sequence, std::string_view opus, bool terminator) {
  std::string out;
  out.push_back(static_cast<char>(kOpus << 5));  // target 0: normal talking
  putVarint(out, sequence);
  putVarint(out, opus.size() | (terminator ? 0x2000 : 0));
  out.append(opus);
  return out;
}

std::optional<Voice> decodeVoice(std::string_view p) {
  if (p.empty()) return std::nullopt;
  const auto header = static_cast<uint8_t>(p[0]);
  if ((header >> 5) != kOpus) return std::nullopt;
  size_t pos = 1;
  const auto session = getVarint(p, pos);
  const auto sequence = getVarint(p, pos);
  const auto size = getVarint(p, pos);
  if (!session || !sequence || !size) return std::nullopt;
  const size_t n = *size & 0x1FFF;
  if (n > p.size() - pos) return std::nullopt;
  Voice v;
  v.session = static_cast<uint32_t>(*session);
  v.sequence = *sequence;
  v.terminator = (*size & 0x2000) != 0;
  v.opus = std::string(p.substr(pos, n));
  return v;
}

}  // namespace hud::mumble
