#pragma once

#include <ctime>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "nav/web_mercator.h"

namespace hud {

// Another TAK user, from their position reports.
struct Teammate {
  std::string uid, callsign;
  std::string group, role;  // team colour and role, as ATAK sends them
  LatLon pos;
  std::optional<double> course;  // true degrees
  double speed = 0;              // m/s
  std::time_t time = 0, stale = 0;
};

struct ChatMessage {
  std::string from, to;  // callsigns; `to` is "All Chat Rooms" for everyone
  std::string text;
  std::time_t time = 0;
  bool outgoing = false;
};

// A spot handed from one user to another, until it is acknowledged.
struct Handoff {
  std::string spotUid, label;
  std::string peerUid, peerCallsign;  // who sent it (incoming) or who it went to (outgoing)
  std::time_t time = 0;
  bool incoming = true;
  bool acked = false;
};

// The team picture the TAK link builds: who else is out there, chat, and
// handoffs. Owned by the frame thread; the network thread hands updates in
// through post*(), which tick() applies.
class Team {
 public:
  // --- frame thread
  void tick(std::time_t now);
  const std::vector<Teammate>& members() const { return members_; }
  // By uid or callsign (case-insensitive).
  const Teammate* find(std::string_view key) const;
  const std::deque<ChatMessage>& chat() const { return chat_; }
  const std::vector<Handoff>& handoffs() const { return handoffs_; }
  // The newest incoming handoff not yet acknowledged.
  const Handoff* pendingIncoming() const;
  void addOutgoing(ChatMessage m);
  void addOutgoing(Handoff h);
  void markAcked(std::string_view spotUid, bool incoming);

  // --- any thread
  void post(Teammate t);
  void post(ChatMessage m);
  void post(Handoff h);
  void postAck(std::string spotUid);  // a peer acknowledged our handoff

  static constexpr size_t kChatKept = 50;

 private:
  void addChat(ChatMessage m);
  void addHandoff(Handoff h);

  std::vector<Teammate> members_;
  std::deque<ChatMessage> chat_;
  std::vector<Handoff> handoffs_;

  std::mutex mutex_;
  std::vector<Teammate> inMembers_;
  std::vector<ChatMessage> inChat_;
  std::vector<Handoff> inHandoffs_;
  std::vector<std::string> inAcks_;
};

}  // namespace hud
