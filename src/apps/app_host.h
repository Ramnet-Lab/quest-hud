#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "apps/hud_app.h"

namespace hud {

enum class Placement { Hidden, Pip, Main };

const char* placementName(Placement p);

// Owns every app and decides which one is in the main view and which is
// picture-in-picture. One app per slot. All safety policy for placement
// lives here, so every input path (controller, console, Jarvis) obeys it.
class AppHost {
 public:
  explicit AppHost(std::vector<std::unique_ptr<HudApp>> apps);
  static AppHost fromRegistry();

  const std::vector<std::unique_ptr<HudApp>>& apps() const { return apps_; }
  HudApp* find(std::string_view id) const;

  HudApp* main() const { return main_; }
  HudApp* pip() const { return pip_; }
  Placement placementOf(const HudApp* app) const;

  // Opens an app where asked. While moving, a request for the main view is
  // downgraded to picture-in-picture unless the app allows it. Returns the
  // placement it ended up in (Hidden if the id is unknown).
  Placement open(std::string_view id, Placement wanted, bool moving);
  void close(std::string_view id);
  void closeTop();  // main view first, then picture-in-picture
  void swap(bool moving);

  // Called every frame: pushes a main-view app out of the centre once the
  // wearer starts moving.
  void enforceSafety(bool moving);

 private:
  void place(HudApp* app, Placement p);

  std::vector<std::unique_ptr<HudApp>> apps_;
  HudApp* main_ = nullptr;
  HudApp* pip_ = nullptr;
};

}  // namespace hud
