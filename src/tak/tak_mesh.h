#pragma once

#include <atomic>
#include <ctime>
#include <string>
#include <string_view>
#include <thread>

#include "nav/position_source.h"
#include "spot/spot_store.h"
#include "tak/cot.h"
#include "tak/team.h"

namespace hud {

// TAK "mesh" networking: CoT events as UDP multicast on the local network,
// the way ATAK, WinTAK and iTAK talk to each other with no server. Off until
// started. Mesh traffic is plain text: anyone on the network sees the user's
// position and every spot, so it is only for networks the user trusts.
class TakMesh {
 public:
  struct Config {
    cot::Self self;
    std::string group = "239.2.3.1";  // ATAK's default SA multicast group
    int port = 6969;
    int ttl = 1;                // stay on the local network
    int pliSeconds = 10;        // own position report interval
    int resendSeconds = 60;     // re-announce local spots for late joiners
    int spotStaleSeconds = 3600;
  };

  TakMesh(Config config, SpotStore& store);
  ~TakMesh();
  TakMesh(const TakMesh&) = delete;
  TakMesh& operator=(const TakMesh&) = delete;

  bool start(std::string& error);
  void stop();
  bool running() const { return sendSocket_ >= 0; }

  // Frame thread: sends local spot changes, own position and re-announcements.
  // While stopped it discards local changes; start() announces every spot.
  void update(const GeoFix& fix, const HeadingFix& heading, std::time_t now);

  // Frame thread: reports the user's drone at the position report rate.
  void updateDrone(const DroneTelemetry& drone, std::time_t now);

  // Team picture built from what others send.
  const Team& team() const { return team_; }

  // Hands a spot to one teammate: the spot goes out addressed to them, with
  // a chat line ATAK users see. Returns a reply for the user.
  std::string handoff(const Spot& spot, const std::string& teammate, std::time_t now);
  // Acknowledges the newest incoming handoff. Returns a reply.
  std::string acknowledge(std::time_t now);
  // Chat to one teammate by callsign, or to everyone ("all").
  std::string chat(const std::string& to, const std::string& text, std::time_t now);

  // One received datagram (public for tests).
  void receive(std::string_view datagram);

  const Config& config() const { return config_; }
  void setCallsign(std::string callsign) { config_.self.callsign = std::move(callsign); }
  int sent() const { return sent_; }
  int received() const { return received_; }

 private:
  void listen();
  void send(const std::string& xml);
  void announceAll(std::time_t now);
  bool isOwn(const std::string& uid) const;

  std::string nextMessageId();

  Config config_;
  SpotStore& store_;
  Team team_;
  int messageCount_ = 0;
  int sendSocket_ = -1, recvSocket_ = -1;
  std::thread thread_;
  std::atomic<bool> stop_{false};
  std::atomic<int> sent_{0}, received_{0};
  std::time_t nextPli_ = 0, nextResend_ = 0, nextDrone_ = 0;
};

}  // namespace hud
