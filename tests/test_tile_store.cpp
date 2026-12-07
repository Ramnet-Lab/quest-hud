#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <thread>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

#include "nav/tile_store.h"

using namespace hud;

namespace {

// A 2x2 PNG, encoded in memory.
std::string tinyPng() {
  const unsigned char px[16] = {255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 9, 9, 9, 255};
  std::string out;
  stbi_write_png_to_func(
      [](void* ctx, void* data, int size) {
        static_cast<std::string*>(ctx)->append(static_cast<char*>(data), size);
      },
      &out, 2, 2, 4, px, 8);
  return out;
}

std::shared_ptr<const Image> waitFor(TileStore& store, TileKey key) {
  for (int i = 0; i < 200; ++i) {
    if (auto img = store.get(key)) return img;
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  return nullptr;
}

TileStore::Config config(std::string cacheDir = {}) {
  TileStore::Config c;
  c.urlTemplate = "https://tiles.test/{z}/{x}/{y}.png";
  c.cacheDir = std::move(cacheDir);
  return c;
}

}  // namespace

TEST_CASE("tile store fills in the URL template") {
  TileStore store(config(), [](const std::string&) { return std::nullopt; });
  CHECK(store.urlFor({3, 4, 5}) == "https://tiles.test/3/4/5.png");
}

TEST_CASE("tile store fetches once, then serves from memory") {
  std::atomic<int> calls{0};
  std::string lastUrl;
  TileStore store(config(), [&](const std::string& url) -> std::optional<std::string> {
    ++calls;
    lastUrl = url;
    return tinyPng();
  });
  CHECK(store.get({1, 0, 1}) == nullptr);  // first ask only queues
  auto img = waitFor(store, {1, 0, 1});
  REQUIRE(img);
  CHECK(img->width == 2);
  CHECK(img->rgba[0] == 255);
  CHECK(lastUrl == "https://tiles.test/1/0/1.png");
  CHECK(store.get({1, 0, 1}) == img);
  CHECK(calls == 1);
}

TEST_CASE("tile store wraps x and rejects y outside the map") {
  TileStore store(config(), [](const std::string&) { return tinyPng(); });
  REQUIRE(waitFor(store, {2, 5, 1}));  // x 5 wraps to 1 at zoom 2
  CHECK(store.get({2, 1, 1}) != nullptr);
  CHECK(store.get({2, 0, 4}) == nullptr);
  CHECK(store.get({2, 0, -1}) == nullptr);
}

TEST_CASE("tile store does not retry a failed tile straight away") {
  std::atomic<int> calls{0};
  TileStore store(config(), [&](const std::string&) -> std::optional<std::string> {
    ++calls;
    return std::string("not an image");
  });
  store.get({0, 0, 0});
  for (int i = 0; i < 50 && calls == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  for (int i = 0; i < 10; ++i) CHECK(store.get({0, 0, 0}) == nullptr);
  std::this_thread::sleep_for(std::chrono::milliseconds(20));
  CHECK(calls == 1);
}

TEST_CASE("tile store reads tiles back from the disk cache") {
  const auto dir = std::filesystem::temp_directory_path() / "quest-hud-test-tiles";
  std::filesystem::remove_all(dir);
  {
    TileStore store(config(dir.string()), [](const std::string&) { return tinyPng(); });
    REQUIRE(waitFor(store, {4, 3, 2}));
  }
  CHECK(std::filesystem::exists(dir / "4" / "3" / "2.img"));
  std::atomic<int> calls{0};
  TileStore offline(config(dir.string()), [&](const std::string&) -> std::optional<std::string> {
    ++calls;
    return std::nullopt;
  });
  CHECK(waitFor(offline, {4, 3, 2}) != nullptr);
  CHECK(calls == 0);
  std::filesystem::remove_all(dir);
}
