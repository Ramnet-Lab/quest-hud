#include "nav/phone_source.h"

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cmath>
#include <nlohmann/json.hpp>

#include "core/log.h"

namespace hud {

std::optional<PhoneReport> parsePhoneReport(std::string_view datagram) {
  const auto doc = nlohmann::json::parse(datagram, nullptr, false);
  if (!doc.is_object() || !doc.contains("lat") || !doc.contains("lon")) return std::nullopt;
  if (!doc["lat"].is_number() || !doc["lon"].is_number()) return std::nullopt;
  PhoneReport r;
  r.lat = doc["lat"].get<double>();
  r.lon = doc["lon"].get<double>();
  if (std::abs(r.lat) > 90 || std::abs(r.lon) > 180) return std::nullopt;
  if (doc.contains("acc") && doc["acc"].is_number()) r.accuracy = doc["acc"].get<float>();
  if (doc.contains("hdg") && doc["hdg"].is_number()) r.heading = doc["hdg"].get<float>();
  return r;
}

PhoneSource::PhoneSource(int port, float staleSeconds) : staleSeconds_(staleSeconds) {
  if (port <= 0) return;  // no socket: fed through receive() only
  socket_ = ::socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  addr.sin_port = htons(static_cast<uint16_t>(port));
  timeval timeout{0, 200 * 1000};  // so the thread notices stop_
  ::setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
  if (socket_ < 0 || ::bind(socket_, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
    HUD_WARN("phone source: cannot listen on UDP %d", port);
    if (socket_ >= 0) ::close(socket_);
    socket_ = -1;
    return;
  }
  HUD_INFO("phone source listening on UDP %d", port);
  thread_ = std::thread([this] { listen(); });
}

PhoneSource::~PhoneSource() {
  stop_ = true;
  if (thread_.joinable()) thread_.join();
  if (socket_ >= 0) ::close(socket_);
}

void PhoneSource::listen() {
  char buf[1024];
  while (!stop_) {
    const ssize_t n = ::recv(socket_, buf, sizeof buf, 0);
    if (n > 0) receive({buf, static_cast<size_t>(n)});
  }
}

void PhoneSource::receive(std::string_view datagram) {
  auto report = parsePhoneReport(datagram);
  if (!report) return;
  std::lock_guard lock(mutex_);
  latest_ = report;
  latestAt_ = std::chrono::steady_clock::now();
}

void PhoneSource::update(const Pose&, float) {
  std::lock_guard lock(mutex_);
  const float age = std::chrono::duration<float>(std::chrono::steady_clock::now() - latestAt_).count();
  if (!latest_ || age > staleSeconds_) {
    fix_.valid = false;
    heading_.valid = false;
    return;
  }
  fix_ = {latest_->lat, latest_->lon, latest_->accuracy, true};
  heading_ = {latest_->heading.value_or(0), latest_->heading.has_value()};
}

}  // namespace hud
