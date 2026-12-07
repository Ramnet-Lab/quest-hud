#include "drone/drone_link.h"

#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string>

#include "core/log.h"

namespace hud {
namespace {

bool isImage(std::string_view d) {
  return (d.size() > 3 && static_cast<uint8_t>(d[0]) == 0xFF && static_cast<uint8_t>(d[1]) == 0xD8) ||
         (d.size() > 8 && d.substr(0, 4) == "\x89PNG");
}

float since(std::chrono::steady_clock::time_point t) {
  return std::chrono::duration<float>(std::chrono::steady_clock::now() - t).count();
}

}  // namespace

DroneLink::DroneLink(int port) : port_(port) {
  if (port <= 0) return;
  socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(port));
  timeval timeout{0, 200 * 1000};  // so the thread notices stop_
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  int rcvbuf = 1 << 20;  // room for a few video frames
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, &rcvbuf, sizeof rcvbuf);
  if (socket_ < 0 || ::bind(socket_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
    HUD_WARN("drone: cannot listen on UDP %d", port);
    if (socket_ >= 0) ::close(socket_);
    socket_ = -1;
    return;
  }
  HUD_INFO("drone link listening on UDP %d", port);
  thread_ = std::thread([this] { listen(); });
}

DroneLink::~DroneLink() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  if (socket_ >= 0) ::close(socket_);
}

void DroneLink::listen() {
  std::string buf(65536, '\0');
  while (!stop_) {
    const ssize_t n = ::recv(socket_, buf.data(), buf.size(), 0);
    if (n > 0) receive({buf.data(), static_cast<size_t>(n)});
  }
}

void DroneLink::receive(std::string_view d) {
  if (isImage(d)) {
    auto img = decodeImage(d);
    if (!img) return;
    auto shared = std::make_shared<const Image>(std::move(*img));
    std::lock_guard lock(mutex_);
    frame_ = {std::move(shared), frame_.seq + 1};
    frameAt_ = std::chrono::steady_clock::now();
    ++frames_;
    return;
  }
  auto t = parseDroneTelemetry(d);
  if (!t) return;
  std::lock_guard lock(mutex_);
  telemetry_ = std::move(t);
  telemetryAt_ = std::chrono::steady_clock::now();
  ++reports_;
}

std::optional<DroneTelemetry> DroneLink::telemetry() const {
  std::lock_guard lock(mutex_);
  return telemetry_;
}

DroneLink::Frame DroneLink::frame() const {
  std::lock_guard lock(mutex_);
  return frame_;
}

bool DroneLink::live(float seconds) const {
  std::lock_guard lock(mutex_);
  return reports_ > 0 && since(telemetryAt_) < seconds;
}

bool DroneLink::videoLive(float seconds) const {
  std::lock_guard lock(mutex_);
  return frames_ > 0 && since(frameAt_) < seconds;
}

}  // namespace hud
