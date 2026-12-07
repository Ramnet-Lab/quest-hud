#include "nav/navigator.h"

#include <algorithm>
#include <cmath>

#include "core/log.h"

namespace hud {
namespace {

// Distance in metres from p to segment ab, on a local flat projection.
double segmentDistance(LatLon p, LatLon a, LatLon b) {
  const double k = std::cos(p.lat * 3.14159265358979 / 180.0);
  const double ax = (a.lon - p.lon) * k, ay = a.lat - p.lat;
  const double bx = (b.lon - p.lon) * k, by = b.lat - p.lat;
  const double dx = bx - ax, dy = by - ay;
  const double len2 = dx * dx + dy * dy;
  const double t = len2 > 0 ? std::clamp(-(ax * dx + ay * dy) / len2, 0.0, 1.0) : 0.0;
  const double x = ax + t * dx, y = ay + t * dy;
  return std::sqrt(x * x + y * y) * 111320.0;  // degrees of latitude to metres
}

}  // namespace

Navigator::Navigator(std::unique_ptr<RouteProvider> provider, Config config)
    : provider_(std::move(provider)), config_(config), worker_([this] { work(); }) {}

Navigator::~Navigator() {
  {
    std::lock_guard lock(mutex_);
    stop_ = true;
  }
  wake_.notify_all();
  worker_.join();
}

const char* Navigator::stateName() const {
  switch (state_) {
    case State::Idle: return "IDLE";
    case State::Routing: return "ROUTING";
    case State::Active: return "ACTIVE";
    case State::Arrived: return "ARRIVED";
    case State::Failed: return "FAILED";
  }
  return "?";
}

void Navigator::navigateTo(LatLon destination) {
  destination_ = destination;
  route_.reset();
  next_.reset();
  message_.clear();
  state_ = State::Routing;
  waitingForFix_ = true;  // the request goes out with the next fix
  ++generation_;
}

void Navigator::cancel() {
  ++generation_;
  state_ = State::Idle;
  destination_.reset();
  route_.reset();
  next_.reset();
  waitingForFix_ = false;
}

void Navigator::requestRoute(LatLon from) {
  ++generation_;
  sinceRoute_ = 0;
  std::lock_guard lock(mutex_);
  job_ = {from, *destination_};
  jobGeneration_ = generation_;
  wake_.notify_one();
}

void Navigator::work() {
  for (;;) {
    std::pair<LatLon, LatLon> job;
    uint64_t gen;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [&] { return stop_ || job_; });
      if (stop_) return;
      job = *job_;
      gen = jobGeneration_;
      job_.reset();
    }
    RouteResult r = provider_->compute(job.first, job.second);
    std::lock_guard lock(mutex_);
    result_ = std::move(r);
    resultGeneration_ = gen;
  }
}

void Navigator::update(const GeoFix& fix, float dt) {
  sinceRoute_ += dt;
  // Collect a finished route request.
  {
    std::lock_guard lock(mutex_);
    if (result_ && resultGeneration_ == generation_ && destination_) {
      if (result_->route) {
        route_ = std::move(result_->route);
        step_ = 0;
        offRouteFor_ = 0;
        state_ = State::Active;
        HUD_INFO("route: %.0f m, %zu steps via %.*s", route_->distance, route_->steps.size(),
                 static_cast<int>(provider_->name().size()), provider_->name().data());
      } else if (!route_) {
        state_ = State::Failed;
        message_ = result_->error;
        HUD_WARN("route failed: %s", message_.c_str());
      }
      result_.reset();
    }
  }
  if (!fix.valid || !destination_) return;
  const LatLon here{fix.latitude, fix.longitude};
  if (waitingForFix_) {
    waitingForFix_ = false;
    requestRoute(here);
  }
  if (state_ == State::Active) track(here, dt);
}

double Navigator::distanceToPath(LatLon here) const {
  const auto& p = route_->path;
  if (p.size() == 1) return distanceMetres(here, p[0]);
  double best = 1e12;
  for (size_t i = 1; i < p.size(); ++i) best = std::min(best, segmentDistance(here, p[i - 1], p[i]));
  return best;
}

void Navigator::track(LatLon here, float dt) {
  const double toDest = distanceMetres(here, *destination_);
  if (toDest <= config_.arriveRadius) {
    state_ = State::Arrived;
    next_ = NextTurn{Turn::Arrive, "You have arrived", toDest,
                     static_cast<float>(bearingDeg(here, *destination_))};
    remaining_ = toDest;
    return;
  }

  // Advance past manoeuvres that were reached, or passed without coming
  // close (GPS noise, cut corners): you are nearer the leg after the
  // manoeuvre than the leg leading to it.
  const auto& steps = route_->steps;
  while (step_ + 1 < steps.size()) {
    const LatLon from = steps[step_].start;
    const LatLon turn = steps[step_ + 1].start;
    const LatLon after = step_ + 2 < steps.size() ? steps[step_ + 2].start : *destination_;
    const bool reached = distanceMetres(here, turn) <= config_.stepRadius;
    const bool passed = segmentDistance(here, turn, after) + 5.0 < segmentDistance(here, from, turn);
    if (!reached && !passed) break;
    ++step_;
  }

  NextTurn n;
  LatLon target = *destination_;
  if (step_ + 1 < steps.size() && steps[step_ + 1].turn != Turn::Arrive) {
    const RouteStep& s = steps[step_ + 1];
    target = s.start;
    n.turn = s.turn;
    n.text = s.text;
  } else {
    n.turn = Turn::Arrive;
    n.text = "Arrive at destination";
  }
  n.distance = distanceMetres(here, target);
  n.bearing = static_cast<float>(bearingDeg(here, target));
  next_ = n;

  remaining_ = n.distance;
  for (size_t i = step_ + 1; i < steps.size(); ++i) remaining_ += steps[i].distance;

  // Reroute after being off the route for a while.
  offRouteFor_ = distanceToPath(here) > config_.offRouteMetres ? offRouteFor_ + dt : 0;
  if (offRouteFor_ >= config_.offRouteSeconds && sinceRoute_ >= config_.rerouteGap) {
    HUD_INFO("off route, rerouting");
    offRouteFor_ = 0;
    requestRoute(here);  // keeps the old route on screen until the new one lands
  }
}

}  // namespace hud
