#include "nav/tile_store.h"

#include <filesystem>
#include <fstream>
#include <sstream>

#include "core/log.h"

namespace hud {
namespace {

void replaceAll(std::string& s, const std::string& what, const std::string& with) {
  for (size_t at = s.find(what); at != std::string::npos; at = s.find(what, at + with.size())) {
    s.replace(at, what.size(), with);
  }
}

std::optional<std::string> readFile(const std::string& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

void writeFile(const std::string& path, const std::string& bytes) {
  std::error_code ec;
  std::filesystem::create_directories(std::filesystem::path(path).parent_path(), ec);
  const std::string tmp = path + ".part";
  {
    std::ofstream out(tmp, std::ios::binary);
    if (!out) return;
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  }
  std::filesystem::rename(tmp, path, ec);  // atomic, so readers never see half a file
}

}  // namespace

TileStore::TileStore(Config config, Fetch fetch)
    : config_(std::move(config)), fetch_(std::move(fetch)), attribution_(config_.attribution) {
  for (int i = 0; i < std::max(1, config_.workers); ++i) workers_.emplace_back([this] { work(); });
}

TileStore::~TileStore() {
  {
    std::lock_guard lock(mutex_);
    stop_ = true;
  }
  wake_.notify_all();
  for (auto& t : workers_) t.join();
}

uint64_t TileStore::pack(TileKey k) {
  return (static_cast<uint64_t>(k.z) << 58) | (static_cast<uint64_t>(k.x) << 29) |
         static_cast<uint64_t>(k.y);
}

std::string TileStore::urlFor(TileKey k) const {
  std::string url = config_.urlTemplate;
  replaceAll(url, "{z}", std::to_string(k.z));
  replaceAll(url, "{x}", std::to_string(k.x));
  replaceAll(url, "{y}", std::to_string(k.y));
  return url;
}

std::string TileStore::cachePath(TileKey k) const {
  return config_.cacheDir + "/" + std::to_string(k.z) + "/" + std::to_string(k.x) + "/" +
         std::to_string(k.y) + ".img";
}

std::string TileStore::attribution() const {
  std::lock_guard lock(mutex_);
  return attribution_;
}

void TileStore::setAttribution(std::string text) {
  std::lock_guard lock(mutex_);
  attribution_ = std::move(text);
}

size_t TileStore::queued() const {
  std::lock_guard lock(mutex_);
  return queue_.size();
}

std::shared_ptr<const Image> TileStore::get(TileKey key) {
  if (key.z < 0 || key.z > 22) return nullptr;
  const int n = 1 << key.z;
  if (key.y < 0 || key.y >= n) return nullptr;
  key.x = ((key.x % n) + n) % n;

  const auto now = std::chrono::steady_clock::now();
  std::lock_guard lock(mutex_);
  auto [it, inserted] = entries_.try_emplace(pack(key));
  Entry& e = it->second;
  e.lastUse = ++useClock_;
  if (e.state == State::Ready) return e.image;

  const bool retry = e.state == State::Failed && now >= e.retryAt;
  if (!inserted && !retry) return nullptr;  // already queued or loading
  e.state = State::Queued;
  queue_.push_front(key);
  while (queue_.size() > config_.maxQueued) {  // the view moved on; forget old requests
    entries_.erase(pack(queue_.back()));
    queue_.pop_back();
  }
  wake_.notify_one();
  return nullptr;
}

std::optional<std::string> TileStore::load(TileKey k) {
  if (!config_.cacheDir.empty()) {
    if (auto bytes = readFile(cachePath(k))) return bytes;
  }
  auto bytes = fetch_(urlFor(k));
  if (bytes && !config_.cacheDir.empty() && decodeImage(*bytes)) writeFile(cachePath(k), *bytes);
  return bytes;
}

void TileStore::work() {
  for (;;) {
    TileKey key;
    {
      std::unique_lock lock(mutex_);
      wake_.wait(lock, [&] { return stop_ || !queue_.empty(); });
      if (stop_) return;
      key = queue_.front();
      queue_.pop_front();
      entries_[pack(key)].state = State::Loading;
    }

    std::optional<Image> image;
    if (auto bytes = load(key)) image = decodeImage(*bytes);
    if (!image) HUD_WARN("tile %d/%d/%d unavailable", key.z, key.x, key.y);

    std::lock_guard lock(mutex_);
    auto it = entries_.find(pack(key));
    if (it == entries_.end()) continue;
    Entry& e = it->second;
    if (image) {
      e.state = State::Ready;
      e.image = std::make_shared<const Image>(std::move(*image));
      ++readyCount_;
      evictLocked();
    } else {
      e.state = State::Failed;
      e.retryAt = std::chrono::steady_clock::now() +
                  std::chrono::milliseconds(static_cast<int>(config_.retrySeconds * 1000));
    }
  }
}

void TileStore::evictLocked() {
  while (readyCount_ > config_.memoryTiles) {
    auto oldest = entries_.end();
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
      if (it->second.state != State::Ready) continue;
      if (oldest == entries_.end() || it->second.lastUse < oldest->second.lastUse) oldest = it;
    }
    if (oldest == entries_.end()) return;
    entries_.erase(oldest);
    --readyCount_;
  }
}

}  // namespace hud
