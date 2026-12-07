#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

#include "core/image.h"
#include "drone/drone_telemetry.h"

namespace hud {

// Receives a drone bridge's UDP stream: JSON telemetry datagrams (see
// drone_telemetry.h) and camera frames, one JPEG or PNG per datagram. The
// bridge keeps each frame under the 64 KB UDP limit. Images are decoded on
// the network thread.
class DroneLink {
 public:
  struct Frame {
    std::shared_ptr<const Image> image;
    uint64_t seq = 0;  // changes with every new frame
  };

  explicit DroneLink(int port);  // port <= 0: no socket, fed through receive()
  ~DroneLink();
  DroneLink(const DroneLink&) = delete;
  DroneLink& operator=(const DroneLink&) = delete;

  std::optional<DroneTelemetry> telemetry() const;
  Frame frame() const;
  // True when telemetry arrived in the last `seconds`.
  bool live(float seconds = 2.0f) const;
  bool videoLive(float seconds = 2.0f) const;
  int port() const { return port_; }
  int reports() const { return reports_; }
  int frames() const { return frames_; }

  void receive(std::string_view datagram);

 private:
  void listen();

  int port_;
  int socket_ = -1;
  std::atomic<bool> stop_{false};
  std::thread thread_;
  std::atomic<int> reports_{0}, frames_{0};

  mutable std::mutex mutex_;
  std::optional<DroneTelemetry> telemetry_;
  Frame frame_;
  std::chrono::steady_clock::time_point telemetryAt_, frameAt_;
};

}  // namespace hud
