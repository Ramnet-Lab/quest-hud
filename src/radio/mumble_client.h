#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "radio/mumble_protocol.h"

namespace hud {

// A Mumble voice-chat client: the voice network the TAK world uses (ATAK's
// Mumble plugins, a Murmur server). Control and voice share one TLS
// connection. All networking runs on its own thread; callers queue sends
// and read snapshots.
class MumbleClient {
 public:
  struct Config {
    std::string host;
    int port = 64738;
    std::string username;
    std::string password;     // server password, if it has one
    std::string channel;      // joined after connecting; empty: stay in the root
    std::string fingerprint;  // expected SHA-256 of the server certificate (hex); empty: accept and report it
  };

  enum class State { Disconnected, Connecting, Connected, Failed };

  struct UserInfo {
    uint32_t session = 0;
    std::string name, channel;
    bool talking = false;  // voice heard in the last 300 ms
    bool muted = false;
    bool self = false;
  };
  struct Snapshot {
    State state = State::Disconnected;
    std::string error;
    std::string fingerprint;  // the server's, once connected
    std::string channel;      // ours
    std::vector<std::string> channels;
    std::vector<UserInfo> users;
  };

  // Called on the network thread for every voice packet from another user.
  using VoiceHandler = std::function<void(const mumble::Voice&)>;
  // Called on the network thread for every text message: sender, text.
  using TextHandler = std::function<void(const std::string&, const std::string&)>;

  MumbleClient(VoiceHandler onVoice, TextHandler onText);
  ~MumbleClient();
  MumbleClient(const MumbleClient&) = delete;
  MumbleClient& operator=(const MumbleClient&) = delete;

  void connect(Config config);
  void disconnect();

  // Any thread: queue one voice packet (from mumble::encodeVoice).
  void sendVoice(std::string packet);
  void joinChannel(std::string name);
  void sendText(std::string text);  // to our channel

  Snapshot snapshot() const;
  State state() const { return state_; }

 private:
  void run(Config config);
  bool open(const Config& config);
  void close();
  void handle(const mumble::Message& m);
  void send(mumble::Type type, std::string_view body);  // network thread only
  void fail(const std::string& why);
  std::string channelName(uint32_t id) const;

  VoiceHandler onVoice_;
  TextHandler onText_;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::atomic<State> state_{State::Disconnected};

  // Network thread only.
  int socket_ = -1;
  void* ctx_ = nullptr;  // SSL_CTX
  void* ssl_ = nullptr;  // SSL
  std::string inbox_;

  struct User {
    std::string name;
    uint32_t channel = 0;
    bool muted = false;
    std::chrono::steady_clock::time_point lastVoice;
  };
  mutable std::mutex mutex_;
  std::string error_, fingerprint_;
  uint32_t session_ = 0;
  std::map<uint32_t, std::string> channels_;
  std::map<uint32_t, User> users_;
  std::deque<std::string> outVoice_;
  std::string wantChannel_;
  std::vector<std::string> outText_;
};

}  // namespace hud
