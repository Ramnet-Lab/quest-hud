#include "xr/xr_runtime.h"

#include <cstring>
#include <vector>

#include "core/log.h"
#include "xr/vulkan_context.h"

namespace hud {

std::string xrResultString(XrInstance instance, XrResult r) {
  char buf[XR_MAX_RESULT_STRING_SIZE] = {};
  if (instance != XR_NULL_HANDLE && XR_SUCCEEDED(xrResultToString(instance, r, buf))) return buf;
  return "XrResult " + std::to_string(static_cast<int>(r));
}

namespace {

const char* stateToString(XrSessionState s) {
  switch (s) {
    case XR_SESSION_STATE_IDLE: return "IDLE";
    case XR_SESSION_STATE_READY: return "READY";
    case XR_SESSION_STATE_SYNCHRONIZED: return "SYNCED";
    case XR_SESSION_STATE_VISIBLE: return "VISIBLE";
    case XR_SESSION_STATE_FOCUSED: return "FOCUSED";
    case XR_SESSION_STATE_STOPPING: return "STOPPING";
    case XR_SESSION_STATE_LOSS_PENDING: return "LOSS_PENDING";
    case XR_SESSION_STATE_EXITING: return "EXITING";
    default: return "UNKNOWN";
  }
}

std::vector<std::string> availableExtensions() {
  uint32_t n = 0;
  xrEnumerateInstanceExtensionProperties(nullptr, 0, &n, nullptr);
  std::vector<XrExtensionProperties> props(n, {XR_TYPE_EXTENSION_PROPERTIES});
  xrEnumerateInstanceExtensionProperties(nullptr, n, &n, props.data());
  std::vector<std::string> out;
  for (const auto& p : props) out.emplace_back(p.extensionName);
  return out;
}

}  // namespace

XrRuntime::XrRuntime(const char* appName) {
  const auto available = availableExtensions();
  HUD_INFO("runtime offers %zu extensions", available.size());

  auto offered = [&](const char* e) {
    for (const auto& a : available)
      if (a == e) return true;
    return false;
  };
  std::vector<const char*> enable = {XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME};
  if (!offered(enable[0]))
    throw std::runtime_error(std::string("runtime lacks required extension ") + enable[0]);
  // Optional: enabled when the runtime has them; features check hasExtension().
  for (const char* e : {XR_FB_PASSTHROUGH_EXTENSION_NAME, XR_EXT_HAND_INTERACTION_EXTENSION_NAME})
    if (offered(e)) enable.push_back(e);
  for (const char* e : enable) enabledExtensions_ += std::string(e) + " ";

  XrInstanceCreateInfo info{XR_TYPE_INSTANCE_CREATE_INFO};
  std::strncpy(info.applicationInfo.applicationName, appName, XR_MAX_APPLICATION_NAME_SIZE - 1);
  std::strncpy(info.applicationInfo.engineName, "QuestHud", XR_MAX_ENGINE_NAME_SIZE - 1);
  info.applicationInfo.applicationVersion = 1;
  info.applicationInfo.apiVersion = XR_API_VERSION_1_0;
  info.enabledExtensionCount = static_cast<uint32_t>(enable.size());
  info.enabledExtensionNames = enable.data();
  HUD_XR_CHECK(XR_NULL_HANDLE, xrCreateInstance(&info, &instance_));

  XrInstanceProperties props{XR_TYPE_INSTANCE_PROPERTIES};
  HUD_XR_CHECK(instance_, xrGetInstanceProperties(instance_, &props));
  HUD_INFO("OpenXR runtime: %s", props.runtimeName);

  XrSystemGetInfo sysInfo{XR_TYPE_SYSTEM_GET_INFO};
  sysInfo.formFactor = XR_FORM_FACTOR_HEAD_MOUNTED_DISPLAY;
  HUD_XR_CHECK(instance_, xrGetSystem(instance_, &sysInfo, &systemId_));

  // Quest-style passthrough is a composition layer under an OPAQUE blend.
  // Without it, fall back to an alpha-blended (see-through) display if offered.
  uint32_t count = 0;
  xrEnumerateEnvironmentBlendModes(instance_, systemId_, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                                   0, &count, nullptr);
  std::vector<XrEnvironmentBlendMode> modes(count);
  xrEnumerateEnvironmentBlendModes(instance_, systemId_, XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO,
                                   count, &count, modes.data());
  blendMode_ = modes.empty() ? XR_ENVIRONMENT_BLEND_MODE_OPAQUE : modes.front();
  const bool fbPassthrough = hasExtension(XR_FB_PASSTHROUGH_EXTENSION_NAME);
  for (auto m : modes) {
    if (fbPassthrough && m == XR_ENVIRONMENT_BLEND_MODE_OPAQUE) blendMode_ = m;
    if (!fbPassthrough && m == XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND) blendMode_ = m;
  }
  HUD_INFO("blend mode: %d", static_cast<int>(blendMode_));
}

XrRuntime::~XrRuntime() {
  if (viewSpace_) xrDestroySpace(viewSpace_);
  if (localSpace_) xrDestroySpace(localSpace_);
  if (session_) xrDestroySession(session_);
  if (instance_) xrDestroyInstance(instance_);
}

bool XrRuntime::hasExtension(const char* name) const {
  return enabledExtensions_.find(name) != std::string::npos;
}

void XrRuntime::createSession(const VulkanContext& vk) {
  const XrGraphicsBindingVulkan2KHR binding = vk.graphicsBinding();
  XrSessionCreateInfo info{XR_TYPE_SESSION_CREATE_INFO};
  info.next = &binding;
  info.systemId = systemId_;
  HUD_XR_CHECK(instance_, xrCreateSession(instance_, &info, &session_));

  XrReferenceSpaceCreateInfo space{XR_TYPE_REFERENCE_SPACE_CREATE_INFO};
  space.poseInReferenceSpace.orientation.w = 1.0f;
  space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_LOCAL;
  HUD_XR_CHECK(instance_, xrCreateReferenceSpace(session_, &space, &localSpace_));
  space.referenceSpaceType = XR_REFERENCE_SPACE_TYPE_VIEW;
  HUD_XR_CHECK(instance_, xrCreateReferenceSpace(session_, &space, &viewSpace_));
}

void XrRuntime::requestExit() {
  if (exitRequested_) return;
  exitRequested_ = true;
  if (running_) {
    xrRequestExitSession(session_);
  } else {
    shouldExit_ = true;
  }
}

bool XrRuntime::pollEvents() {
  XrEventDataBuffer event{XR_TYPE_EVENT_DATA_BUFFER};
  while (xrPollEvent(instance_, &event) == XR_SUCCESS) {
    switch (event.type) {
      case XR_TYPE_EVENT_DATA_SESSION_STATE_CHANGED:
        handleStateChange(reinterpret_cast<XrEventDataSessionStateChanged&>(event).state);
        break;
      case XR_TYPE_EVENT_DATA_INSTANCE_LOSS_PENDING:
        HUD_WARN("instance loss pending");
        shouldExit_ = true;
        break;
      default:
        break;
    }
    event = {XR_TYPE_EVENT_DATA_BUFFER};
  }
  return !shouldExit_;
}

void XrRuntime::handleStateChange(XrSessionState state) {
  stateName_ = stateToString(state);
  HUD_INFO("session state: %s", stateName_.c_str());
  switch (state) {
    case XR_SESSION_STATE_READY: {
      XrSessionBeginInfo begin{XR_TYPE_SESSION_BEGIN_INFO};
      begin.primaryViewConfigurationType = XR_VIEW_CONFIGURATION_TYPE_PRIMARY_STEREO;
      HUD_XR_CHECK(instance_, xrBeginSession(session_, &begin));
      running_ = true;
      break;
    }
    case XR_SESSION_STATE_STOPPING:
      xrEndSession(session_);
      running_ = false;
      if (exitRequested_) shouldExit_ = true;
      break;
    case XR_SESSION_STATE_EXITING:
    case XR_SESSION_STATE_LOSS_PENDING:
      running_ = false;
      shouldExit_ = true;
      break;
    default:
      break;
  }
}

XrRuntime::Frame XrRuntime::beginFrame() {
  XrFrameWaitInfo waitInfo{XR_TYPE_FRAME_WAIT_INFO};
  XrFrameState state{XR_TYPE_FRAME_STATE};
  HUD_XR_CHECK(instance_, xrWaitFrame(session_, &waitInfo, &state));
  XrFrameBeginInfo beginInfo{XR_TYPE_FRAME_BEGIN_INFO};
  HUD_XR_CHECK(instance_, xrBeginFrame(session_, &beginInfo));
  return {state.predictedDisplayTime, state.shouldRender == XR_TRUE};
}

void XrRuntime::endFrame(const Frame& f,
                         std::span<const XrCompositionLayerBaseHeader* const> layers) {
  XrFrameEndInfo end{XR_TYPE_FRAME_END_INFO};
  end.displayTime = f.displayTime;
  end.environmentBlendMode = blendMode_;
  end.layerCount = f.shouldRender ? static_cast<uint32_t>(layers.size()) : 0;
  end.layers = layers.data();
  HUD_XR_CHECK(instance_, xrEndFrame(session_, &end));
}

std::optional<Pose> XrRuntime::locateHead(XrTime time) const {
  XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
  if (XR_FAILED(xrLocateSpace(viewSpace_, localSpace_, time, &loc))) return std::nullopt;
  constexpr XrSpaceLocationFlags kNeeded =
      XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
  if ((loc.locationFlags & kNeeded) != kNeeded) return std::nullopt;
  const auto& p = loc.pose;
  return Pose{{p.position.x, p.position.y, p.position.z},
              {p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w}};
}

}  // namespace hud
