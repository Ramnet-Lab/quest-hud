#pragma once

#include <ctime>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

#include "spot/spot.h"

namespace hud {

// Every spot the HUD knows: the user's own and those received over TAK.
// Owned by the frame thread; network threads hand remote spots in through
// post()/postDelete(), which tick() applies on the frame thread.
class SpotStore {
 public:
  struct Outgoing {
    Spot spot;
    bool deleted = false;
  };

  // uidPrefix makes local uids unique across devices, e.g. "HUD-1a2b3c4d".
  explicit SpotStore(std::string uidPrefix);

  // --- frame thread
  // Adds a local spot: assigns uid, label ("S<n>") and time if unset.
  const Spot& add(Spot s);
  // Replaces the spot with s.uid. False if there is none.
  bool replace(const Spot& s);
  bool remove(std::string_view uid);
  void clearLocal();

  // By uid, by label (case-insensitive), or "last" for the newest local spot.
  Spot* find(std::string_view key);
  const std::vector<Spot>& all() const { return spots_; }

  // Applies posted remote changes and drops stale remote spots.
  void tick(std::time_t now);
  // Local changes waiting to be sent. Bearing lines stay local.
  std::vector<Outgoing> takeOutgoing();

  // --- any thread
  void post(Spot remote);
  void postDelete(std::string uid);

 private:
  void queue(const Spot& s, bool deleted);

  std::string prefix_;
  int next_ = 1;
  std::vector<Spot> spots_;
  std::vector<Outgoing> outgoing_;

  std::mutex inboxMutex_;
  std::vector<Spot> inbox_;
  std::vector<std::string> inboxDeletes_;
};

}  // namespace hud
