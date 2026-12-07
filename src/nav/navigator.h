#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "nav/position_source.h"
#include "nav/route.h"

namespace hud {

// Turn-by-turn guidance. Owns the route provider, asks it for routes on a
// background thread, and tracks progress along the route each frame. All
// methods except the constructor and destructor are for the frame thread.
class Navigator {
 public:
  enum class State { Idle, Routing, Active, Arrived, Failed };

  struct Config {
    double arriveRadius = 15;   // metres from the destination
    double stepRadius = 12;     // metres from a manoeuvre to count it as reached
    double offRouteMetres = 45;
    float offRouteSeconds = 8;  // how long off the route before rerouting
    float rerouteGap = 20;      // minimum seconds between reroutes
  };

  struct NextTurn {
    Turn turn = Turn::Other;
    std::string text;
    double distance = 0;  // metres from here to the manoeuvre
    float bearing = 0;    // true bearing from here to the manoeuvre point
  };

  explicit Navigator(std::unique_ptr<RouteProvider> provider) : Navigator(std::move(provider), Config{}) {}
  Navigator(std::unique_ptr<RouteProvider> provider, Config config);
  ~Navigator();
  Navigator(const Navigator&) = delete;
  Navigator& operator=(const Navigator&) = delete;

  // Starts routing from the next position fix to `destination`.
  void navigateTo(LatLon destination);
  void cancel();

  // Feed the current fix once per frame.
  void update(const GeoFix& fix, float dt);

  State state() const { return state_; }
  const char* stateName() const;
  std::string_view providerName() const { return provider_->name(); }
  const std::string& message() const { return message_; }  // why routing failed
  const Route* route() const { return route_ ? &*route_ : nullptr; }
  std::optional<LatLon> destination() const { return destination_; }
  std::optional<NextTurn> next() const { return next_; }
  double remaining() const { return remaining_; }  // metres to the destination

 private:
  void requestRoute(LatLon from);
  void work();
  void track(LatLon here, float dt);
  double distanceToPath(LatLon here) const;

  std::unique_ptr<RouteProvider> provider_;
  Config config_;

  // Frame-thread state.
  State state_ = State::Idle;
  std::optional<LatLon> destination_;
  std::optional<Route> route_;
  std::optional<NextTurn> next_;
  std::string message_;
  size_t step_ = 0;  // index of the step being walked
  double remaining_ = 0;
  float offRouteFor_ = 0;
  float sinceRoute_ = 0;
  bool waitingForFix_ = false;
  uint64_t generation_ = 0;  // bumps on every new request; stale results are dropped

  // Shared with the worker.
  std::mutex mutex_;
  std::condition_variable wake_;
  std::optional<std::pair<LatLon, LatLon>> job_;  // from, to
  uint64_t jobGeneration_ = 0;
  std::optional<RouteResult> result_;
  uint64_t resultGeneration_ = 0;
  bool stop_ = false;
  std::thread worker_;
};

}  // namespace hud
