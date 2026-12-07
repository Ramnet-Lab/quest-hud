#include "nav/google_tiles.h"

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <thread>

#include "core/log.h"

namespace hud {
namespace {

using nlohmann::json;

// Dark map in the HUD's greens: dim land, brighter roads, readable labels.
json hudStyle() {
  auto rule = [](const char* feature, const char* element, json stylers) {
    json r{{"stylers", std::move(stylers)}};
    if (feature) r["featureType"] = feature;
    if (element) r["elementType"] = element;
    return r;
  };
  return json::array({
      rule("all", "geometry", {{{"color", "#06140f"}}}),
      rule("landscape", "geometry", {{{"color", "#081a13"}}}),
      rule("poi.park", "geometry", {{{"color", "#0b2a1c"}}}),
      rule("water", "geometry", {{{"color", "#04202a"}}}),
      rule("road", "geometry", {{{"color", "#1f5a43"}}}),
      rule("road.highway", "geometry", {{{"color", "#2f8a64"}}}),
      rule("all", "labels.text.fill", {{{"color", "#8affc8"}}}),
      rule("all", "labels.text.stroke", {{{"color", "#020806"}}}),
      rule("all", "labels.icon", {{{"visibility", "off"}}}),
      rule("transit", nullptr, {{{"visibility", "simplified"}}}),
  });
}

// Fetches the copyright string for the current view, at most every few
// seconds and only when the view has moved, on its own thread.
class Copyright {
 public:
  Copyright(net::HttpFn http, std::string session, std::string key)
      : http_(std::move(http)), session_(std::move(session)), key_(std::move(key)),
        worker_([this] { work(); }) {}

  ~Copyright() {
    {
      std::lock_guard lock(mutex_);
      stop_ = true;
    }
    wake_.notify_all();
    worker_.join();
  }

  void attach(TileStore* store) {
    std::lock_guard lock(mutex_);
    store_ = store;
  }

  void note(int zoom, LatLon nw, LatLon se) {
    std::lock_guard lock(mutex_);
    const LatLon c{(nw.lat + se.lat) / 2, (nw.lon + se.lon) / 2};
    const double span = std::max(nw.lat - se.lat, 1e-6);
    if (zoom == lastZoom_ && std::abs(c.lat - last_.lat) < span / 2 &&
        std::abs(c.lon - last_.lon) < span / 2) {
      return;
    }
    pending_ = {zoom, nw, se};
    wake_.notify_one();
  }

 private:
  struct View {
    int zoom;
    LatLon nw, se;
  };

  void work() {
    for (;;) {
      View v;
      {
        std::unique_lock lock(mutex_);
        wake_.wait(lock, [&] { return stop_ || pending_; });
        if (stop_) return;
        v = *pending_;
        pending_.reset();
        lastZoom_ = v.zoom;
        last_ = {(v.nw.lat + v.se.lat) / 2, (v.nw.lon + v.se.lon) / 2};
      }
      char q[256];
      std::snprintf(q, sizeof q, "&zoom=%d&north=%.6f&south=%.6f&east=%.6f&west=%.6f", v.zoom,
                    v.nw.lat, v.se.lat, v.se.lon, v.nw.lon);
      const auto body = net::httpGet(http_, "https://tile.googleapis.com/tile/v1/viewport?session=" +
                                                session_ + "&key=" + key_ + q);
      if (body) {
        const json doc = json::parse(*body, nullptr, false);
        const std::string text = doc.is_object() ? doc.value("copyright", std::string()) : "";
        std::lock_guard lock(mutex_);
        if (store_) store_->setAttribution(text.empty() ? "Google Maps" : "Google Maps  " + text);
      }
      std::unique_lock lock(mutex_);  // rate limit
      wake_.wait_for(lock, std::chrono::seconds(3), [&] { return stop_; });
    }
  }

  net::HttpFn http_;
  std::string session_, key_;
  TileStore* store_ = nullptr;  // guarded by mutex_
  std::mutex mutex_;
  std::condition_variable wake_;
  std::optional<View> pending_;
  int lastZoom_ = -1;
  LatLon last_{};
  bool stop_ = false;
  std::thread worker_;
};

// Keeps the copyright fetcher alive as long as the store.
class GoogleTileStore final : public TileStore {
 public:
  GoogleTileStore(Config cfg, Fetch fetch, std::shared_ptr<Copyright> copyright)
      : TileStore(std::move(cfg), std::move(fetch)), copyright_(std::move(copyright)) {
    copyright_->attach(this);
  }
  ~GoogleTileStore() { copyright_->attach(nullptr); }

 private:
  std::shared_ptr<Copyright> copyright_;
};

}  // namespace

std::unique_ptr<TileStore> makeGoogleTileStore(net::HttpFn http, const std::string& apiKey) {
  const json body{{"mapType", "roadmap"},     {"language", "en-US"},
                  {"region", "US"},           {"scale", "scaleFactor2x"},
                  {"highDpi", true},          {"styles", hudStyle()}};
  net::HttpRequest req;
  req.method = "POST";
  req.url = "https://tile.googleapis.com/v1/createSession?key=" + apiKey;
  req.body = body.dump();
  req.headers = {"Content-Type: application/json"};
  const net::HttpResponse res = http(req);
  const json doc = json::parse(res.body, nullptr, false);
  if (!res.ok() || !doc.is_object() || !doc.contains("session")) {
    std::string why = res.status ? "HTTP " + std::to_string(res.status) : "no network";
    if (doc.is_object() && doc.contains("error")) why += ": " + doc["error"].value("message", "");
    HUD_WARN("Google Map Tiles session failed (%s)", why.c_str());
    return nullptr;
  }
  const std::string session = doc["session"].get<std::string>();
  HUD_INFO("Google Map Tiles session created");

  auto copyright = std::make_shared<Copyright>(http, session, apiKey);
  TileStore::Config cfg;
  cfg.urlTemplate =
      "https://tile.googleapis.com/v1/2dtiles/{z}/{x}/{y}?session=" + session + "&key=" + apiKey;
  cfg.attribution = "Google Maps";
  cfg.cacheDir.clear();  // Google tiles may not be stored beyond HTTP cache rules
  cfg.allowTint = false;
  cfg.onView = [weak = std::weak_ptr<Copyright>(copyright)](int z, LatLon nw, LatLon se) {
    if (auto c = weak.lock()) c->note(z, nw, se);
  };
  return std::make_unique<GoogleTileStore>(
      cfg, [http](const std::string& url) { return net::httpGet(http, url); }, copyright);
}

}  // namespace hud
