#pragma once

#include <memory>
#include <string>
#include <vector>

#include "apps/app_host.h"

namespace hud::test {

class FakeApp final : public HudApp {
 public:
  FakeApp(std::string id, int order, bool mainWhileMoving = false)
      : id_(std::move(id)), order_(order), mainWhileMoving_(mainWhileMoving) {}
  std::string_view id() const override { return id_; }
  std::string_view title() const override { return id_; }
  int order() const override { return order_; }
  bool allowMainWhileMoving() const override { return mainWhileMoving_; }
  void draw(ImDrawList&, ImVec2, ImVec2, const HudContext&) override {}
  std::string handleCommand(const Command& c) override {
    return c.verb == "ping" ? "pong " + c.rest(0) : "";
  }

 private:
  std::string id_;
  int order_;
  bool mainWhileMoving_;
};

// Host with apps "b"(order 2), "a"(1), and "cam"(3, allowed in main while moving).
inline AppHost makeHost() {
  std::vector<std::unique_ptr<HudApp>> apps;
  apps.push_back(std::make_unique<FakeApp>("b", 2));
  apps.push_back(std::make_unique<FakeApp>("a", 1));
  apps.push_back(std::make_unique<FakeApp>("cam", 3, true));
  return AppHost(std::move(apps));
}

}  // namespace hud::test
