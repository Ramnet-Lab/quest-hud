#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hud::mumble {

// The parts of the Mumble protocol (1.4, "legacy" voice format) the HUD
// uses. Control messages go over TLS as: 2-byte type, 4-byte length (both
// big-endian), protobuf body. Voice rides inside the same TLS stream as
// UDPTunnel messages, so no separate UDP encryption is needed.

enum class Type : uint16_t {
  Version = 0,
  UDPTunnel = 1,
  Authenticate = 2,
  Ping = 3,
  Reject = 4,
  ServerSync = 5,
  ChannelRemove = 6,
  ChannelState = 7,
  UserRemove = 8,
  UserState = 9,
  TextMessage = 11,
  CryptSetup = 15,
  CodecVersion = 21,
  ServerConfig = 24,
};

// One framed control message.
std::string frame(Type type, std::string_view body);
// Splits complete messages off the front of `buffer`; leaves a partial one.
struct Message {
  Type type;
  std::string body;
};
std::vector<Message> unframe(std::string& buffer);

// --- outgoing bodies
std::string versionBody(const std::string& release, const std::string& os);  // announces 1.4.0
std::string authenticateBody(const std::string& username, const std::string& password);
std::string pingBody(uint64_t timestamp);
std::string joinChannelBody(uint32_t session, uint32_t channel);
std::string textMessageBody(uint32_t channel, const std::string& text);

// --- incoming bodies (only the fields the HUD reads)
struct ServerSync {
  uint32_t session = 0;
  std::string welcome;
};
struct ChannelState {
  uint32_t id = 0;
  std::optional<uint32_t> parent;
  std::optional<std::string> name;
};
struct UserState {
  uint32_t session = 0;
  std::optional<std::string> name;
  std::optional<uint32_t> channel;
  std::optional<bool> mute, selfMute, deaf, selfDeaf;
};
struct Reject {
  uint32_t type = 0;
  std::string reason;
};
struct TextMessage {
  uint32_t actor = 0;
  std::string message;
};
std::optional<ServerSync> parseServerSync(std::string_view body);
std::optional<ChannelState> parseChannelState(std::string_view body);
std::optional<UserState> parseUserState(std::string_view body);
std::optional<uint32_t> parseUserRemove(std::string_view body);  // session
std::optional<uint32_t> parseChannelRemove(std::string_view body);
Reject parseReject(std::string_view body);
std::optional<TextMessage> parseTextMessage(std::string_view body);

// --- voice (legacy format), Opus only
// Mumble's own variable-length integer (not protobuf's).
void putVarint(std::string& out, uint64_t v);
std::optional<uint64_t> getVarint(std::string_view in, size_t& pos);

// Client to server: header, sequence, Opus frame (terminator marks the
// last frame of a transmission).
std::string encodeVoice(uint64_t sequence, std::string_view opus, bool terminator);
struct Voice {
  uint32_t session = 0;  // who is speaking
  uint64_t sequence = 0;
  std::string opus;
  bool terminator = false;
};
// Server to client.
std::optional<Voice> decodeVoice(std::string_view packet);

}  // namespace hud::mumble
