#pragma once

#include <imgui.h>

#include <string>
#include <string_view>

#include "core/command.h"
#include "core/registry.h"
#include "hud/hud_context.h"
#include "hud/input.h"

namespace hud {

// A HUD application: something the selector can open picture-in-picture or
// in the main view. Each app lives in its own .cpp and registers itself.
class HudApp {
 public:
  virtual ~HudApp() = default;

  virtual std::string_view id() const = 0;     // command name, e.g. "map"
  virtual std::string_view title() const = 0;  // shown in the selector and title bar
  virtual int order() const { return 100; }    // position in the selector

  // Most apps must not cover the centre of the view while walking.
  virtual bool allowMainWhileMoving() const { return false; }

  // Controller input while this app has focus (it is in the main view, or
  // in picture-in-picture with nothing in main) and the selector is closed.
  virtual void handleInput(const InputEvents&, float /*dt*/) {}

  // Called every frame the app is open, before draw.
  virtual void update(const HudContext&) {}

  // Draws the content area. `origin`/`size` exclude the title bar.
  virtual void draw(ImDrawList& dl, ImVec2 origin, ImVec2 size, const HudContext& ctx) = 0;

  // App-specific commands ("app notes add ..."). Returns a reply, or empty
  // if the command was not understood.
  virtual std::string handleCommand(const Command&) { return {}; }
};

using AppRegistry = Registry<HudApp>;

}  // namespace hud

// Registers an app from its own .cpp. Adding an app = adding one file.
#define HUD_REGISTER_APP(Class)                                                     \
  namespace {                                                                       \
  const bool kRegistered =                                                          \
      ::hud::AppRegistry::add(#Class, [] { return std::make_unique<Class>(); });    \
  }
