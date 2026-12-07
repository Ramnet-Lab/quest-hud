#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "core/image.h"
#include "nav/web_mercator.h"

namespace hud {

struct TileKey {
  int z = 0;
  int x = 0;
  int y = 0;
  bool operator==(const TileKey&) const = default;
};

// Slippy-map raster tiles: fetched on background threads, kept on disk and
// in memory. Callers ask for a tile every frame with get(); it returns null
// until the tile is ready. Nothing here touches the network directly: the
// fetch function is injected, so tests and other platforms supply their own.
class TileStore {
 public:
  // Returns the response body, or nothing on failure.
  using Fetch = std::function<std::optional<std::string>(const std::string& url)>;

  struct Config {
    std::string urlTemplate;  // e.g. "https://tile.openstreetmap.org/{z}/{x}/{y}.png"
    std::string attribution;  // shown on the map, required by tile providers
    std::string cacheDir;     // empty: memory only
    size_t memoryTiles = 192;
    size_t maxQueued = 48;     // older requests are dropped beyond this
    int workers = 2;
    float retrySeconds = 30;  // after a failed fetch
    bool allowTint = true;    // false: the provider's terms forbid recolouring tiles
    // Told what the map is showing (zoom, north-west and south-east corners),
    // for providers whose attribution depends on the view. May be empty.
    std::function<void(int zoom, LatLon nw, LatLon se)> onView;
  };

  TileStore(Config config, Fetch fetch);
  virtual ~TileStore();
  TileStore(const TileStore&) = delete;
  TileStore& operator=(const TileStore&) = delete;

  // The tile's image, or null while it loads. Queues a load if needed.
  // x wraps around the date line; y outside the map returns null.
  std::shared_ptr<const Image> get(TileKey key);

  std::string urlFor(TileKey key) const;
  std::string attribution() const;
  void setAttribution(std::string text);  // any thread
  bool allowTint() const { return config_.allowTint; }
  void noteView(int zoom, LatLon nw, LatLon se) const {
    if (config_.onView) config_.onView(zoom, nw, se);
  }
  size_t queued() const;

 private:
  enum class State { Queued, Loading, Ready, Failed };
  struct Entry {
    State state = State::Queued;
    std::shared_ptr<const Image> image;
    uint64_t lastUse = 0;
    std::chrono::steady_clock::time_point retryAt;
  };

  static uint64_t pack(TileKey k);
  std::string cachePath(TileKey k) const;
  std::optional<std::string> load(TileKey k);
  void work();
  void evictLocked();

  Config config_;
  Fetch fetch_;
  std::string attribution_;  // guarded by mutex_
  mutable std::mutex mutex_;
  std::condition_variable wake_;
  std::unordered_map<uint64_t, Entry> entries_;
  std::deque<TileKey> queue_;  // newest first
  uint64_t useClock_ = 0;
  size_t readyCount_ = 0;
  bool stop_ = false;
  std::vector<std::thread> workers_;
};

}  // namespace hud
