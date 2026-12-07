#include "apps/app_host.h"

#include <algorithm>

#include "core/log.h"

namespace hud {

const char* placementName(Placement p) {
  switch (p) {
    case Placement::Pip: return "PIP";
    case Placement::Main: return "MAIN";
    default: return "HIDDEN";
  }
}

AppHost::AppHost(std::vector<std::unique_ptr<HudApp>> apps) : apps_(std::move(apps)) {
  std::stable_sort(apps_.begin(), apps_.end(),
                   [](const auto& a, const auto& b) { return a->order() < b->order(); });
}

AppHost AppHost::fromRegistry() {
  AppHost host(AppRegistry::createAll());
  for (const auto& a : host.apps()) HUD_INFO("app loaded: %.*s", (int)a->id().size(), a->id().data());
  return host;
}

HudApp* AppHost::find(std::string_view id) const {
  for (const auto& a : apps_)
    if (a->id() == id) return a.get();
  return nullptr;
}

Placement AppHost::placementOf(const HudApp* app) const {
  if (app && app == main_) return Placement::Main;
  if (app && app == pip_) return Placement::Pip;
  return Placement::Hidden;
}

void AppHost::place(HudApp* app, Placement p) {
  if (main_ == app) main_ = nullptr;
  if (pip_ == app) pip_ = nullptr;
  if (p == Placement::Main) main_ = app;  // replaces whatever held the slot
  if (p == Placement::Pip) pip_ = app;
}

Placement AppHost::open(std::string_view id, Placement wanted, bool moving) {
  HudApp* app = find(id);
  if (!app) return Placement::Hidden;
  if (wanted == Placement::Main && moving && !app->allowMainWhileMoving()) wanted = Placement::Pip;
  place(app, wanted);
  return wanted;
}

void AppHost::close(std::string_view id) {
  if (HudApp* app = find(id)) place(app, Placement::Hidden);
}

void AppHost::closeTop() {
  if (main_) {
    main_ = nullptr;
  } else {
    pip_ = nullptr;
  }
}

void AppHost::swap(bool moving) {
  HudApp* oldMain = main_;
  HudApp* oldPip = pip_;
  if (oldPip && moving && !oldPip->allowMainWhileMoving()) return;
  main_ = oldPip;
  pip_ = oldMain;
}

void AppHost::enforceSafety(bool moving) {
  if (moving && main_ && !main_->allowMainWhileMoving()) {
    HUD_INFO("moving: %.*s moved from main to picture-in-picture", (int)main_->id().size(),
             main_->id().data());
    place(main_, Placement::Pip);
  }
}

}  // namespace hud
