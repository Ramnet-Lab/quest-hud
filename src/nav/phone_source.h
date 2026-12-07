#pragma once

#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

#include "nav/position_source.h"

namespace hud {

// One position report from the phone companion app (or tools/phone_sim.py).
// Wire format: a UDP datagram holding a JSON object,
//   {"lat": 51.47, "lon": -0.0015, "acc": 4.0, "hdg": 87.5}
// lat/lon required (degrees), acc metres and hdg (true heading of the
// phone, degrees) optional.
struct PhoneReport {
  double lat = 0;
  double lon = 0;
  float accuracy = -1;
  std::optional<float> heading;
};

std::optional<PhoneReport> parsePhoneReport(std::string_view datagram);

// Listens for phone reports on a UDP port. The fix goes stale, and stops
// being valid, when reports stop arriving.
class PhoneSource final : public PositionSource {
 public:
  explicit PhoneSource(int port, float staleSeconds = 3.0f);
  ~PhoneSource() override;
  PhoneSource(const PhoneSource&) = delete;
  PhoneSource& operator=(const PhoneSource&) = delete;

  std::string_view name() const override { return "PHONE"; }
  void update(const Pose& head, float dt) override;
  GeoFix fix() const override { return fix_; }
  HeadingFix heading() const override { return heading_; }

  bool listening() const { return socket_ >= 0; }

  // Feeds a datagram as if it had arrived on the socket (tests).
  void receive(std::string_view datagram);

 private:
  void listen();

  float staleSeconds_;
  int socket_ = -1;
  std::atomic<bool> stop_{false};
  std::thread thread_;

  std::mutex mutex_;
  std::optional<PhoneReport> latest_;
  std::chrono::steady_clock::time_point latestAt_;

  GeoFix fix_;           // frame thread
  HeadingFix heading_;   // frame thread
};

}  // namespace hud
