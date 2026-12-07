#pragma once

#include <optional>
#include <span>
#include <string>

#include "core/math.h"
#include "xr/xr_includes.h"

namespace hud {

class VulkanContext;

// OpenXR instance, system, session and frame loop. Knows nothing about the HUD.
class XrRuntime {
 public:
  explicit XrRuntime(const char* appName);
  ~XrRuntime();
  XrRuntime(const XrRuntime&) = delete;
  XrRuntime& operator=(const XrRuntime&) = delete;

  void createSession(const VulkanContext& vk);

  // Drains the event queue. Returns false once the app should exit.
  bool pollEvents();
  bool sessionRunning() const { return running_; }
  void requestExit();

  struct Frame {
    XrTime displayTime = 0;
    bool shouldRender = false;
  };
  Frame beginFrame();
  void endFrame(const Frame& f, std::span<const XrCompositionLayerBaseHeader* const> layers);

  // Head (VIEW space) pose in the LOCAL world space.
  std::optional<Pose> locateHead(XrTime time) const;

  XrInstance instance() const { return instance_; }
  XrSystemId systemId() const { return systemId_; }
  XrSession session() const { return session_; }
  XrSpace worldSpace() const { return localSpace_; }
  const std::string& stateName() const { return stateName_; }
  bool hasExtension(const char* name) const;

 private:
  void handleStateChange(XrSessionState state);

  XrInstance instance_ = XR_NULL_HANDLE;
  XrSystemId systemId_ = XR_NULL_SYSTEM_ID;
  XrSession session_ = XR_NULL_HANDLE;
  XrSpace localSpace_ = XR_NULL_HANDLE;
  XrSpace viewSpace_ = XR_NULL_HANDLE;
  XrEnvironmentBlendMode blendMode_ = XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
  std::string enabledExtensions_;
  std::string stateName_ = "IDLE";
  bool running_ = false;
  bool exitRequested_ = false;
  bool shouldExit_ = false;
};

}  // namespace hud
