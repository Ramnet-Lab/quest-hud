#include "radar/radar_source.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>

#include "core/log.h"

namespace hud {

RadarSource::RadarSource(int port) : port_(port) {
  if (port <= 0) return;
  socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(port));
  timeval timeout{0, 200 * 1000};  // so the thread notices stop_
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  if (socket_ < 0 || ::bind(socket_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
    HUD_WARN("radar: cannot listen on UDP %d", port);
    if (socket_ >= 0) ::close(socket_);
    socket_ = -1;
    return;
  }
  HUD_INFO("radar listening on UDP %d", port);
  thread_ = std::thread([this] { listen(); });
}

RadarSource::~RadarSource() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  if (socket_ >= 0) ::close(socket_);
}

void RadarSource::listen() {
  std::string buf(65536, '\0');
  while (!stop_) {
    const ssize_t n = ::recv(socket_, buf.data(), buf.size(), 0);
    if (n > 0) receive({buf.data(), static_cast<size_t>(n)});
  }
}

void RadarSource::receive(std::string_view datagram) {
  auto frame = parseRadarFrame(datagram);
  if (!frame) return;
  std::lock_guard lock(mutex_);
  latest_ = std::move(frame);
  latestAt_ = std::chrono::steady_clock::now();
  ++frames_;
}

std::optional<RadarFrame> RadarSource::take() {
  std::lock_guard lock(mutex_);
  std::optional<RadarFrame> out;
  out.swap(latest_);
  return out;
}

bool RadarSource::live(float seconds) const {
  std::lock_guard lock(mutex_);
  if (frames_ == 0) return false;
  return std::chrono::duration<float>(std::chrono::steady_clock::now() - latestAt_).count() < seconds;
}

}  // namespace hud
