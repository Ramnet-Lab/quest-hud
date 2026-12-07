#include "tak/tak_mesh.h"

#include <algorithm>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>

#include "core/log.h"

namespace hud {

TakMesh::TakMesh(Config config, SpotStore& store) : config_(std::move(config)), store_(store) {}

TakMesh::~TakMesh() { stop(); }

bool TakMesh::start(std::string& error) {
  if (running()) return true;
  in_addr group{};
  if (::inet_pton(AF_INET, config_.group.c_str(), &group) != 1) {
    error = "bad multicast group " + config_.group;
    return false;
  }

  recvSocket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  const int on = 1;
  ::setsockopt(recvSocket_, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
#ifdef SO_REUSEPORT
  ::setsockopt(recvSocket_, SOL_SOCKET, SO_REUSEPORT, &on, sizeof on);  // share the port with other TAK apps
#endif
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(config_.port));
  ip_mreq join{};
  join.imr_multiaddr = group;
  join.imr_interface.s_addr = htonl(INADDR_ANY);
  timeval timeout{0, 200 * 1000};  // so the thread notices stop_
  ::setsockopt(recvSocket_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  if (recvSocket_ < 0 || ::bind(recvSocket_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 ||
      ::setsockopt(recvSocket_, IPPROTO_IP, IP_ADD_MEMBERSHIP, &join, sizeof join) != 0) {
    error = std::string("cannot join ") + config_.group + ": " + std::strerror(errno);
    if (recvSocket_ >= 0) ::close(recvSocket_);
    recvSocket_ = -1;
    return false;
  }

  sendSocket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  const unsigned char ttl = static_cast<unsigned char>(config_.ttl);
  ::setsockopt(sendSocket_, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof ttl);

  stop_ = false;
  thread_ = std::thread([this] { listen(); });
  nextPli_ = nextResend_ = 0;
  store_.takeOutgoing();  // announceAll covers them
  announceAll(std::time(nullptr));
  HUD_INFO("TAK mesh on %s:%d as %s", config_.group.c_str(), config_.port, config_.self.callsign.c_str());
  return true;
}

void TakMesh::stop() {
  if (!running()) return;
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  ::close(recvSocket_);
  ::close(sendSocket_);
  recvSocket_ = sendSocket_ = -1;
  HUD_INFO("TAK mesh off");
}

void TakMesh::update(const GeoFix& fix, const HeadingFix& heading, std::time_t now) {
  if (!running()) {
    store_.takeOutgoing();
    return;
  }
  for (const auto& o : store_.takeOutgoing()) {
    send(o.deleted ? cot::encodeDelete(o.spot.uid, config_.self, now)
                   : cot::encodeSpot(o.spot, config_.self, now, config_.spotStaleSeconds));
  }
  if (fix.valid && now >= nextPli_) {
    send(cot::encodeSelf(config_.self, fix, heading, now, config_.pliSeconds * 3));
    nextPli_ = now + config_.pliSeconds;
  }
  if (now >= nextResend_) announceAll(now);
}

void TakMesh::updateDrone(const DroneTelemetry& drone, std::time_t now) {
  if (!running() || now < nextDrone_) return;
  send(cot::encodeDrone(config_.self, drone, now, config_.pliSeconds * 3));
  nextDrone_ = now + std::max(2, config_.pliSeconds / 2);  // drones move fast
}

void TakMesh::announceAll(std::time_t now) {
  for (const Spot& s : store_.all()) {
    if (!s.remote && !s.isLine()) send(cot::encodeSpot(s, config_.self, now, config_.spotStaleSeconds));
  }
  nextResend_ = now + config_.resendSeconds;
}

void TakMesh::send(const std::string& xml) {
  sockaddr_in to{};
  to.sin_family = AF_INET;
  to.sin_port = htons(static_cast<uint16_t>(config_.port));
  ::inet_pton(AF_INET, config_.group.c_str(), &to.sin_addr);
  if (::sendto(sendSocket_, xml.data(), xml.size(), 0, reinterpret_cast<sockaddr*>(&to), sizeof to) < 0) {
    HUD_WARN("TAK send failed: %s", std::strerror(errno));
    return;
  }
  ++sent_;
}

void TakMesh::listen() {
  std::string buf(65536, '\0');
  while (!stop_) {
    const ssize_t n = ::recv(recvSocket_, buf.data(), buf.size(), 0);
    if (n > 0) receive({buf.data(), static_cast<size_t>(n)});
  }
}

bool TakMesh::isOwn(const std::string& uid) const {
  const std::string& me = config_.self.uid;
  return uid.compare(0, me.size(), me) == 0;  // own position, own spots and deletes
}

void TakMesh::receive(std::string_view datagram) {
  const auto ev = cot::decode(datagram);
  if (!ev || isOwn(ev->uid)) return;
  ++received_;
  if (!ev->deleteUid.empty()) {
    store_.postDelete(ev->deleteUid);
  } else if (auto spot = cot::toSpot(*ev)) {
    store_.post(std::move(*spot));
  }
}

}  // namespace hud
