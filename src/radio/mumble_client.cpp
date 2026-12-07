#include "radio/mumble_client.h"

#include <netdb.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>

#include "core/log.h"

namespace hud {
namespace {

SSL* sslOf(void* p) { return static_cast<SSL*>(p); }

std::string hex(const unsigned char* d, unsigned n) {
  std::string out;
  char b[4];
  for (unsigned i = 0; i < n; ++i) {
    std::snprintf(b, sizeof b, "%02x", d[i]);
    out += b;
  }
  return out;
}

std::string normaliseFingerprint(std::string s) {
  std::string out;
  for (char c : s) {
    if (std::isxdigit(static_cast<unsigned char>(c))) out.push_back(static_cast<char>(std::tolower(c)));
  }
  return out;
}

constexpr auto kTalkHold = std::chrono::milliseconds(300);

}  // namespace

MumbleClient::MumbleClient(VoiceHandler onVoice, TextHandler onText)
    : onVoice_(std::move(onVoice)), onText_(std::move(onText)) {}

MumbleClient::~MumbleClient() { disconnect(); }

void MumbleClient::connect(Config config) {
  disconnect();
  stop_ = false;
  state_ = State::Connecting;
  {
    std::lock_guard lock(mutex_);
    error_.clear();
    fingerprint_.clear();
    channels_.clear();
    users_.clear();
    session_ = 0;
    wantChannel_ = config.channel;
  }
  thread_ = std::thread([this, config = std::move(config)] { run(config); });
}

void MumbleClient::disconnect() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  if (state_ != State::Failed) state_ = State::Disconnected;
}

void MumbleClient::sendVoice(std::string packet) {
  std::lock_guard lock(mutex_);
  if (outVoice_.size() > 50) outVoice_.pop_front();  // stalled link: drop old audio, not new
  outVoice_.push_back(std::move(packet));
}

void MumbleClient::joinChannel(std::string name) {
  std::lock_guard lock(mutex_);
  wantChannel_ = std::move(name);
}

void MumbleClient::sendText(std::string text) {
  std::lock_guard lock(mutex_);
  outText_.push_back(std::move(text));
}

void MumbleClient::fail(const std::string& why) {
  {
    std::lock_guard lock(mutex_);
    error_ = why;
  }
  HUD_WARN("radio: %s", why.c_str());
  state_ = State::Failed;
}

bool MumbleClient::open(const Config& config) {
  addrinfo hints{}, *res = nullptr;
  hints.ai_socktype = SOCK_STREAM;
  const std::string port = std::to_string(config.port);
  if (getaddrinfo(config.host.c_str(), port.c_str(), &hints, &res) != 0 || !res) {
    fail("cannot resolve " + config.host);
    return false;
  }
  for (addrinfo* a = res; a && socket_ < 0; a = a->ai_next) {
    socket_ = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
    if (socket_ >= 0 && ::connect(socket_, a->ai_addr, a->ai_addrlen) != 0) {
      ::close(socket_);
      socket_ = -1;
    }
  }
  freeaddrinfo(res);
  if (socket_ < 0) {
    fail("cannot connect to " + config.host + ":" + port);
    return false;
  }

  SSL_CTX* ctx = SSL_CTX_new(TLS_client_method());
  SSL_CTX_set_min_proto_version(ctx, TLS1_2_VERSION);
  ctx_ = ctx;
  SSL* ssl = SSL_new(ctx);
  ssl_ = ssl;
  SSL_set_fd(ssl, socket_);
  SSL_set_tlsext_host_name(ssl, config.host.c_str());
  if (SSL_connect(ssl) != 1) {
    char buf[200];
    ERR_error_string_n(ERR_get_error(), buf, sizeof buf);
    fail(std::string("TLS handshake failed: ") + buf);
    return false;
  }

  // Murmur servers normally use self-signed certificates, so trust is by
  // fingerprint: checked when one is configured, reported otherwise.
  X509* cert = SSL_get1_peer_certificate(ssl);
  if (!cert) {
    fail("server sent no certificate");
    return false;
  }
  unsigned char md[EVP_MAX_MD_SIZE];
  unsigned n = 0;
  X509_digest(cert, EVP_sha256(), md, &n);
  X509_free(cert);
  const std::string fp = hex(md, n);
  {
    std::lock_guard lock(mutex_);
    fingerprint_ = fp;
  }
  if (!config.fingerprint.empty() && normaliseFingerprint(config.fingerprint) != fp) {
    fail("server certificate does not match the expected fingerprint (got " + fp + ")");
    return false;
  }
  if (config.fingerprint.empty()) HUD_WARN("radio: server certificate not pinned, SHA-256 %s", fp.c_str());

  timeval timeout{0, 10 * 1000};  // short reads so the thread can send between them
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  return true;
}

void MumbleClient::close() {
  if (ssl_) {
    SSL_shutdown(sslOf(ssl_));
    SSL_free(sslOf(ssl_));
    ssl_ = nullptr;
  }
  if (ctx_) {
    SSL_CTX_free(static_cast<SSL_CTX*>(ctx_));
    ctx_ = nullptr;
  }
  if (socket_ >= 0) {
    ::close(socket_);
    socket_ = -1;
  }
  inbox_.clear();
}

void MumbleClient::send(mumble::Type type, std::string_view body) {
  const std::string bytes = mumble::frame(type, body);
  if (SSL_write(sslOf(ssl_), bytes.data(), static_cast<int>(bytes.size())) <= 0) fail("connection lost (write)");
}

void MumbleClient::run(Config config) {
  if (!open(config)) {
    close();
    return;
  }
  send(mumble::Type::Version, mumble::versionBody("quest-hud 0.1", "Quest"));
  send(mumble::Type::Authenticate, mumble::authenticateBody(config.username, config.password));

  auto nextPing = std::chrono::steady_clock::now();
  char buf[16384];
  while (!stop_ && state_ != State::Failed) {
    const int n = SSL_read(sslOf(ssl_), buf, sizeof buf);
    if (n > 0) {
      inbox_.append(buf, n);
      for (const auto& m : mumble::unframe(inbox_)) handle(m);
    } else {
      const int err = SSL_get_error(sslOf(ssl_), n);
      if (err == SSL_ERROR_ZERO_RETURN) {
        fail("server closed the connection");
        break;
      }
      if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE &&
          !(err == SSL_ERROR_SYSCALL && (errno == EAGAIN || errno == EWOULDBLOCK))) {
        fail("connection lost");
        break;
      }
    }

    std::deque<std::string> voice;
    std::vector<std::string> text;
    uint32_t joinTo = 0;
    bool join = false;
    {
      std::lock_guard lock(mutex_);
      voice.swap(outVoice_);
      text.swap(outText_);
      if (state_ == State::Connected && !wantChannel_.empty() && users_.count(session_)) {
        for (const auto& [id, name] : channels_) {
          if (name == wantChannel_) {
            joinTo = id;
            join = users_[session_].channel != id;
          }
        }
        if (!join && joinTo == 0) {
          // Unknown channel: say so once and give up on it.
          error_ = "no channel named " + wantChannel_;
          wantChannel_.clear();
        } else if (!join) {
          wantChannel_.clear();  // already there
        }
      }
    }
    if (state_ != State::Connected) voice.clear();
    for (const auto& v : voice) send(mumble::Type::UDPTunnel, v);
    if (join) {
      send(mumble::Type::UserState, mumble::joinChannelBody(session_, joinTo));
      std::lock_guard lock(mutex_);
      wantChannel_.clear();
    }
    for (const auto& t : text) {
      uint32_t channel = 0;
      {
        std::lock_guard lock(mutex_);
        channel = users_.count(session_) ? users_[session_].channel : 0;
      }
      send(mumble::Type::TextMessage, mumble::textMessageBody(channel, t));
    }

    const auto now = std::chrono::steady_clock::now();
    if (now >= nextPing) {  // the server drops clients silent for 30 s
      send(mumble::Type::Ping, mumble::pingBody(static_cast<uint64_t>(now.time_since_epoch().count())));
      nextPing = now + std::chrono::seconds(15);
    }
  }
  close();
  if (state_ != State::Failed) state_ = State::Disconnected;
}

void MumbleClient::handle(const mumble::Message& m) {
  using mumble::Type;
  switch (m.type) {
    case Type::UDPTunnel: {
      auto v = mumble::decodeVoice(m.body);
      if (!v) return;
      {
        std::lock_guard lock(mutex_);
        if (auto it = users_.find(v->session); it != users_.end()) it->second.lastVoice = std::chrono::steady_clock::now();
      }
      if (onVoice_) onVoice_(*v);
      return;
    }
    case Type::ServerSync: {
      if (auto s = mumble::parseServerSync(m.body)) {
        std::lock_guard lock(mutex_);
        session_ = s->session;
        state_ = State::Connected;
        HUD_INFO("radio: connected, session %u", session_);
      }
      return;
    }
    case Type::ChannelState: {
      if (auto c = mumble::parseChannelState(m.body)) {
        std::lock_guard lock(mutex_);
        if (c->name) channels_[c->id] = *c->name;
        else channels_.try_emplace(c->id, "");
      }
      return;
    }
    case Type::ChannelRemove: {
      if (auto id = mumble::parseChannelRemove(m.body)) {
        std::lock_guard lock(mutex_);
        channels_.erase(*id);
      }
      return;
    }
    case Type::UserState: {
      if (auto u = mumble::parseUserState(m.body)) {
        std::lock_guard lock(mutex_);
        User& user = users_[u->session];
        if (u->name) user.name = *u->name;
        if (u->channel) user.channel = *u->channel;
        if (u->mute || u->selfMute) user.muted = u->mute.value_or(false) || u->selfMute.value_or(false);
      }
      return;
    }
    case Type::UserRemove: {
      if (auto s = mumble::parseUserRemove(m.body)) {
        std::lock_guard lock(mutex_);
        users_.erase(*s);
      }
      return;
    }
    case Type::TextMessage: {
      if (auto t = mumble::parseTextMessage(m.body); t && onText_) {
        std::string from;
        {
          std::lock_guard lock(mutex_);
          if (auto it = users_.find(t->actor); it != users_.end()) from = it->second.name;
        }
        onText_(from, t->message);
      }
      return;
    }
    case Type::Reject: {
      const auto r = mumble::parseReject(m.body);
      fail("server rejected login: " + (r.reason.empty() ? "type " + std::to_string(r.type) : r.reason));
      return;
    }
    default:
      return;  // Version, Ping, CryptSetup (UDP keys: voice goes over TLS instead), CodecVersion, ServerConfig...
  }
}

std::string MumbleClient::channelName(uint32_t id) const {
  auto it = channels_.find(id);
  return it == channels_.end() ? std::to_string(id) : (it->second.empty() ? "Root" : it->second);
}

MumbleClient::Snapshot MumbleClient::snapshot() const {
  Snapshot s;
  s.state = state_;
  const auto now = std::chrono::steady_clock::now();
  std::lock_guard lock(mutex_);
  s.error = error_;
  s.fingerprint = fingerprint_;
  for (const auto& [id, name] : channels_) s.channels.push_back(name.empty() ? "Root" : name);
  if (auto it = users_.find(session_); it != users_.end()) s.channel = channelName(it->second.channel);
  for (const auto& [session, u] : users_) {
    UserInfo info;
    info.session = session;
    info.name = u.name;
    info.channel = channelName(u.channel);
    info.talking = now - u.lastVoice < kTalkHold;
    info.muted = u.muted;
    info.self = session == session_;
    s.users.push_back(std::move(info));
  }
  return s;
}

}  // namespace hud
