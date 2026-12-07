#include "tak/team.h"

#include <algorithm>
#include <cctype>

namespace hud {
namespace {

bool sameText(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
         });
}

}  // namespace

void Team::tick(std::time_t now) {
  std::vector<Teammate> members;
  std::vector<ChatMessage> chat;
  std::vector<Handoff> handoffs;
  std::vector<std::string> acks;
  {
    std::lock_guard lock(mutex_);
    members.swap(inMembers_);
    chat.swap(inChat_);
    handoffs.swap(inHandoffs_);
    acks.swap(inAcks_);
  }
  for (auto& t : members) {
    auto it = std::find_if(members_.begin(), members_.end(), [&](const Teammate& m) { return m.uid == t.uid; });
    if (it == members_.end()) members_.push_back(std::move(t));
    else if (t.time >= it->time) *it = std::move(t);
  }
  for (auto& m : chat) addChat(std::move(m));
  for (auto& h : handoffs) addHandoff(std::move(h));
  for (const auto& uid : acks) markAcked(uid, false);
  // Keep a member a while past stale so the user sees them go grey first.
  constexpr std::time_t kGrace = 300;
  std::erase_if(members_, [&](const Teammate& m) { return m.stale > 0 && now > m.stale + kGrace; });
}

const Teammate* Team::find(std::string_view key) const {
  for (const auto& m : members_) {
    if (m.uid == key || sameText(m.callsign, key)) return &m;
  }
  return nullptr;
}

const Handoff* Team::pendingIncoming() const {
  for (auto it = handoffs_.rbegin(); it != handoffs_.rend(); ++it) {
    if (it->incoming && !it->acked) return &*it;
  }
  return nullptr;
}

void Team::addOutgoing(ChatMessage m) {
  m.outgoing = true;
  addChat(std::move(m));
}

void Team::addOutgoing(Handoff h) {
  h.incoming = false;
  addHandoff(std::move(h));
}

void Team::markAcked(std::string_view spotUid, bool incoming) {
  for (auto& h : handoffs_) {
    if (h.spotUid == spotUid && h.incoming == incoming) h.acked = true;
  }
}

void Team::addChat(ChatMessage m) {
  chat_.push_back(std::move(m));
  while (chat_.size() > kChatKept) chat_.pop_front();
}

void Team::addHandoff(Handoff h) {
  // A repeat of the same handoff (spots are re-announced) is not new.
  for (auto& e : handoffs_) {
    if (e.spotUid == h.spotUid && e.incoming == h.incoming && e.peerUid == h.peerUid) return;
  }
  handoffs_.push_back(std::move(h));
}

void Team::post(Teammate t) {
  std::lock_guard lock(mutex_);
  inMembers_.push_back(std::move(t));
}

void Team::post(ChatMessage m) {
  std::lock_guard lock(mutex_);
  inChat_.push_back(std::move(m));
}

void Team::post(Handoff h) {
  std::lock_guard lock(mutex_);
  inHandoffs_.push_back(std::move(h));
}

void Team::postAck(std::string spotUid) {
  std::lock_guard lock(mutex_);
  inAcks_.push_back(std::move(spotUid));
}

}  // namespace hud
