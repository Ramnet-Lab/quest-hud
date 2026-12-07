#include "app/hud_application.h"

#include <imgui.h>

#include <chrono>
#include <ctime>
#include <thread>
#include <vector>

#include "app/command_router.h"
#include "apps/app_host.h"
#include "core/log.h"
#include "core/safety_governor.h"
#include "hud/app_selector.h"
#include "hud/follow_placement.h"
#include "hud/hud_canvas.h"
#include "hud/panel_chrome.h"
#include "hud/panel_layout.h"
#include "hud/drone_overlay.h"
#include "hud/team_overlay.h"
#include "hud/radar_overlay.h"
#include "hud/spot_overlay.h"
#include "nav/geo_frame.h"
#include "render/panel_surface.h"
#include "render/texture_cache.h"
#include "drone/drone_spotter.h"
#include "radar/radar_scene.h"
#include "spot/spotter.h"
#include "tak/tak_mesh.h"
#include "xr/passthrough.h"
#include "xr/vulkan_context.h"
#include "xr/xr_input.h"
#include "xr/xr_runtime.h"

namespace hud {
namespace {

// Frame: 1.4 m x 0.875 m at 1.15 m, roughly 63 x 42 degrees of view.
constexpr QuadLayer::Spec kFrameSpec{1600, 1000, 1.4f, 0.875f};
// Main view sits 0.3 m behind the frame so the frame's widgets stay on top.
constexpr QuadLayer::Spec kMainSpec{1536, 960, 1.2f, 0.75f};
constexpr QuadLayer::Spec kPipSpec{768, 480, 0.4f, 0.25f};

// Everything that lives for one OpenXR session.
class HudSession {
 public:
  HudSession(XrRuntime& xr, VulkanContext& vk, PlatformServices& services)
      : xr_(xr),
        services_(services),
        input_(xr.instance(), xr.session(), xr.hasExtension(XR_EXT_HAND_INTERACTION_EXTENSION_NAME)),
        frame_(xr.instance(), xr.session(), vk, kFrameSpec, font()),
        main_(xr.instance(), xr.session(), vk, kMainSpec, font()),
        pip_(xr.instance(), xr.session(), vk, kPipSpec, font()),
        apps_(AppHost::fromRegistry()),
        router_(apps_, selector_, safety_) {
    ctx_.position = services_.position.get();
    ctx_.tiles = services_.tiles.get();
    ctx_.nav = services_.navigator.get();
    router_.attach(services_.position.get(), services_.navigator.get());
    if (services_.spots) {
      // No depth range finder yet; the camera (if any) gives stadiametric ranges.
      spotter_ = std::make_unique<Spotter>(*services_.spots, nullptr, services_.camera.get());
      ctx_.spots = services_.spots.get();
      ctx_.spotter = spotter_.get();
      router_.attachSpots(spotter_.get(), services_.spots.get(), services_.tak.get());
    }
    ctx_.apps = &apps_;
    if (services_.tak) ctx_.team = &services_.tak->team();
    if (services_.radio) {
      ctx_.radio = services_.radio.get();
      router_.attachRadio(services_.radio.get());
    }
    if (services_.drone && services_.spots) {
      drone_ = std::make_unique<DroneSpotter>(*services_.drone, *services_.spots);
      ctx_.drone = drone_.get();
      router_.attachDrone(drone_.get(), spotter_.get());
    }
    if (services_.radar) {
      ctx_.radar = &radar_;
      router_.attachRadar(&radar_, services_.radar.get());
    }
    if (xr.hasExtension(XR_FB_PASSTHROUGH_EXTENSION_NAME)) {
      passthrough_ = std::make_unique<Passthrough>(xr.instance(), xr.session());
    } else {
      HUD_WARN("runtime has no XR_FB_passthrough; HUD will float over black");
    }
  }

  // One frame of input, simulation and rendering. Returns layers to submit.
  std::vector<const XrCompositionLayerBaseHeader*> tick(const XrRuntime::Frame& frame, float dt) {
    std::vector<const XrCompositionLayerBaseHeader*> layers;
    runCommands();
    const auto head = xr_.locateHead(frame.displayTime);
    if (!frame.shouldRender || !head) return layers;
    if (passthrough_) layers.push_back(passthrough_->composition());  // real world, bottom

    updateState(*head, dt, frame.displayTime);
    handleInput(input_.poll());
    if (safety_.hidden()) return layers;  // panic hide: real world only

    const Pose anchor = placement_.update(*head, dt);
    frameAnchor_ = anchor;
    if (HudApp* app = apps_.main()) {
      main_.layer().setPose(offsetPose(anchor, layout_.mainOffset));
      drawApp(main_, *app, "MAIN", dt);
      layers.push_back(main_.layer().composition(xr_.worldSpace()));
    }
    if (HudApp* app = apps_.pip()) {
      const bool moving = ctx_.safety.moving;
      pip_.layer().setPose(offsetPose(anchor, moving ? layout_.pipMovingOffset : layout_.pipOffset));
      pip_.layer().setScale(moving ? layout_.pipMovingScale : 1.0f);
      drawApp(pip_, *app, "PIP", dt);
      layers.push_back(pip_.layer().composition(xr_.worldSpace()));
    }
    frame_.layer().setPose(anchor);
    drawFrame(dt);
    layers.push_back(frame_.layer().composition(xr_.worldSpace()));  // on top
    return layers;
  }

 private:
  std::string font() const { return services_.assetDir + "/Cousine-Regular.ttf"; }

  void runCommands() {
    if (!services_.commands) return;
    for (const auto& c : services_.commands->drain()) {
      HUD_INFO("> %s => %s", c.verb.c_str(), router_.execute(c).c_str());
    }
  }

  void updateState(const Pose& head, float dt, XrTime time) {
    safety_.update(head.position, dt);
    apps_.enforceSafety(safety_.moving());
    services_.position->update(head, dt);
    const GeoFix fix = services_.position->fix();
    const HeadingFix heading = services_.position->heading();
    if (services_.navigator) services_.navigator->update(fix, dt);

    // Spotting: point with the controller or hand, else look.
    if (spotter_) {
      const auto aim = input_.aim(xr_.worldSpace(), time);
      const Pose& ray = aim && !spotter_->useGaze ? *aim : head;
      spotter_->track(GeoFrame(head, heading, fix), ray.position, forward(ray));
    }
    const std::time_t now = std::time(nullptr);
    if (services_.spots) services_.spots->tick(now);
    if (services_.tak) services_.tak->update(fix, heading, now);
    if (drone_) {
      drone_->update();
      if (services_.tak && drone_->live()) services_.tak->updateDrone(*drone_->telemetry(), now);
    }
    if (services_.radar) radar_.update(head, dt, services_.radar->take());

    ctx_.head = head;
    ctx_.headValid = true;
    ctx_.frame.dt = dt;
    if (dt > 0) ctx_.frame.fps += (1.0f / dt - ctx_.frame.fps) * 0.05f;
    ctx_.frame.sessionState = xr_.stateName();
    ctx_.safety = {safety_.moving(), safety_.override().has_value(), safety_.speed()};
    if ((statusTimer_ -= dt) <= 0) {
      ctx_.device = services_.system->poll();
      statusTimer_ = 1.0f;
    }
  }

  void handleInput(const InputEvents& in) {
    // Push-to-talk works everywhere, even with the HUD hidden.
    if (services_.radio) services_.radio->setButton(in.talk);
    if (in.hide) safety_.toggleHidden();
    if (safety_.hidden()) return;
    if (in.menu) selector_.toggle();
    if (selector_.isOpen()) {
      selector_.handle(in, apps_, safety_.moving());
      return;
    }
    // Drone view in main: the trigger spots under its crosshair instead.
    if (drone_ && apps_.main() && apps_.main()->id() == "drone" &&
        drone_->handleInput(in, ctx_.frame.dt, spotter_ ? spotter_->affiliation : Affiliation::Hostile)) {
      if (drone_->message() != lastDroneMessage_) {
        lastDroneMessage_ = drone_->message();
        HUD_INFO("drone: %s", lastDroneMessage_.c_str());
      }
      return;
    }
    if (spotter_ && spotter_->handleInput(in, ctx_.frame.dt)) {
      if (spotter_->message() != lastSpotMessage_) {
        lastSpotMessage_ = spotter_->message();
        HUD_INFO("spot: %s", lastSpotMessage_.c_str());
      }
      return;
    }
    // A acknowledges a target handed to us, before its usual swap.
    if (in.confirm && services_.tak && services_.tak->team().pendingIncoming()) {
      HUD_INFO("team: %s", services_.tak->acknowledge(std::time(nullptr)).c_str());
      return;
    }
    if (in.confirm) apps_.swap(safety_.moving());
    if (in.back) apps_.closeTop();
    if (HudApp* focused = apps_.main() ? apps_.main() : apps_.pip()) {
      focused->handleInput(in, ctx_.frame.dt);
    }
  }

  void drawApp(PanelSurface& panel, HudApp& app, const char* tag, float dt) {
    panel.surface().render(dt, [&] {
      HudContext c = ctx_;
      c.fonts = panel.surface().fonts();
      c.textures = &panel.surface().textures();
      app.update(c);
      ImDrawList& dl = *ImGui::GetBackgroundDrawList();
      const std::string title(app.title());
      const ContentRect r = drawPanelChrome(dl, ImGui::GetIO().DisplaySize, title.c_str(), tag, c);
      app.draw(dl, r.origin, r.size, c);
    });
  }

  void drawFrame(float dt) {
    frame_.surface().render(dt, [&] {
      HudContext c = ctx_;
      c.fonts = frame_.surface().fonts();
      c.textures = &frame_.surface().textures();
      ImDrawList& dl = *ImGui::GetBackgroundDrawList();
      const ImVec2 size = ImGui::GetIO().DisplaySize;
      canvas_.draw(dl, size, c);
      drawRadarInView(dl, size, c, frameAnchor_, kFrameSpec.widthMeters, kFrameSpec.heightMeters);
      drawTeamInView(dl, size, c, frameAnchor_, kFrameSpec.widthMeters, kFrameSpec.heightMeters);
      drawDroneInView(dl, size, c, frameAnchor_, kFrameSpec.widthMeters, kFrameSpec.heightMeters);
      drawSpotsInView(dl, size, c, frameAnchor_, kFrameSpec.widthMeters, kFrameSpec.heightMeters);
      selector_.draw(dl, size, apps_, c);
    });
  }

  XrRuntime& xr_;
  PlatformServices& services_;
  XrInput input_;
  std::unique_ptr<Passthrough> passthrough_;
  PanelSurface frame_, main_, pip_;
  HudCanvas canvas_;
  AppHost apps_;
  AppSelector selector_;
  SafetyGovernor safety_;
  CommandRouter router_;
  FollowPlacement placement_;
  PanelLayout layout_;
  HudContext ctx_;
  std::unique_ptr<Spotter> spotter_;
  std::unique_ptr<DroneSpotter> drone_;
  RadarScene radar_;
  std::string lastSpotMessage_, lastDroneMessage_;
  Pose frameAnchor_;
  float statusTimer_ = 0;
};

}  // namespace

HudApplication::HudApplication(PlatformServices services) : services_(std::move(services)) {}

int HudApplication::run(const std::atomic<bool>& quit) {
  XrRuntime xr("QuestHud");
  VulkanContext vk(xr.instance(), xr.systemId());
  xr.createSession(vk);
  HudSession session(xr, vk, services_);

  XrTime lastTime = 0;
  while (xr.pollEvents()) {
    if (quit) xr.requestExit();
    if (!xr.sessionRunning()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
      continue;
    }
    const XrRuntime::Frame frame = xr.beginFrame();
    const float dt = lastTime ? static_cast<float>(frame.displayTime - lastTime) * 1e-9f : 0.0f;
    lastTime = frame.displayTime;
    const auto layers = session.tick(frame, dt);
    xr.endFrame(frame, layers);
  }
  HUD_INFO("session ended");
  return 0;
}

}  // namespace hud
