#pragma once

#include <atomic>
#include <chrono>
#include <mutex>
#include <optional>
#include <string_view>
#include <thread>

#include "radar/radar_frame.h"

namespace hud {

// Receives radar frames over UDP from the Pi bridge (see radar_frame.h).
class RadarSource {
 public:
  explicit RadarSource(int port);  // port <= 0: no socket, fed through receive()
  ~RadarSource();
  RadarSource(const RadarSource&) = delete;
  RadarSource& operator=(const RadarSource&) = delete;

  // Frame thread: the newest frame, once; nullopt when nothing new arrived.
  std::optional<RadarFrame> take();
  // True when a frame arrived in the last `seconds`.
  bool live(float seconds = 2.0f) const;
  int port() const { return port_; }
  int frames() const { return frames_; }

  void receive(std::string_view datagram);

 private:
  void listen();

  int port_;
  int socket_ = -1;
  std::atomic<bool> stop_{false};
  std::thread thread_;
  std::atomic<int> frames_{0};

  mutable std::mutex mutex_;
  std::optional<RadarFrame> latest_;
  std::chrono::steady_clock::time_point latestAt_;
};

}  // namespace hud
