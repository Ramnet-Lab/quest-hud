#include "spot/spot_store.h"

#include <algorithm>
#include <cctype>

namespace hud {
namespace {

bool equalsNoCase(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
         });
}

}  // namespace

SpotStore::SpotStore(std::string uidPrefix) : prefix_(std::move(uidPrefix)) {}

const Spot& SpotStore::add(Spot s) {
  const int n = next_++;
  if (s.uid.empty()) s.uid = prefix_ + ".spot." + std::to_string(n);
  if (s.label.empty()) s.label = "S" + std::to_string(n);
  if (s.time == 0) s.time = std::time(nullptr);
  s.remote = false;
  spots_.push_back(std::move(s));
  queue(spots_.back(), false);
  return spots_.back();
}

bool SpotStore::replace(const Spot& s) {
  for (Spot& e : spots_) {
    if (e.uid != s.uid) continue;
    e = s;
    if (!e.remote) queue(e, false);
    return true;
  }
  return false;
}

bool SpotStore::remove(std::string_view uid) {
  const auto it = std::find_if(spots_.begin(), spots_.end(), [&](const Spot& s) { return s.uid == uid; });
  if (it == spots_.end()) return false;
  if (!it->remote) queue(*it, true);
  spots_.erase(it);
  return true;
}

void SpotStore::clearLocal() {
  for (const Spot& s : spots_) {
    if (!s.remote) queue(s, true);
  }
  std::erase_if(spots_, [](const Spot& s) { return !s.remote; });
}

Spot* SpotStore::find(std::string_view key) {
  if (key == "last") {
    for (auto it = spots_.rbegin(); it != spots_.rend(); ++it) {
      if (!it->remote) return &*it;
    }
    return nullptr;
  }
  for (Spot& s : spots_) {
    if (s.uid == key || equalsNoCase(s.label, key)) return &s;
  }
  return nullptr;
}

void SpotStore::tick(std::time_t now) {
  std::vector<Spot> in;
  std::vector<std::string> deletes;
  {
    std::lock_guard lock(inboxMutex_);
    in.swap(inbox_);
    deletes.swap(inboxDeletes_);
  }
  for (Spot& r : in) {
    r.remote = true;
    const auto it = std::find_if(spots_.begin(), spots_.end(), [&](const Spot& s) { return s.uid == r.uid; });
    if (it == spots_.end()) {
      spots_.push_back(std::move(r));
    } else if (it->remote) {  // never let the network overwrite a local spot
      *it = std::move(r);
    }
  }
  for (const std::string& uid : deletes) {
    std::erase_if(spots_, [&](const Spot& s) { return s.remote && s.uid == uid; });
  }
  std::erase_if(spots_, [&](const Spot& s) { return s.remote && s.stale != 0 && s.stale < now; });
}

std::vector<SpotStore::Outgoing> SpotStore::takeOutgoing() {
  std::vector<Outgoing> out;
  out.swap(outgoing_);
  return out;
}

void SpotStore::post(Spot remote) {
  std::lock_guard lock(inboxMutex_);
  inbox_.push_back(std::move(remote));
}

void SpotStore::postDelete(std::string uid) {
  std::lock_guard lock(inboxMutex_);
  inboxDeletes_.push_back(std::move(uid));
}

void SpotStore::queue(const Spot& s, bool deleted) {
  if (s.isLine()) return;
  // Keep only the newest change per spot.
  std::erase_if(outgoing_, [&](const Outgoing& o) { return o.spot.uid == s.uid; });
  outgoing_.push_back({s, deleted});
}

}  // namespace hud
