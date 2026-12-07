#include "xr/passthrough.h"

#include "core/log.h"

namespace hud {
namespace {

template <class Fn>
Fn load(XrInstance xr, const char* name) {
  PFN_xrVoidFunction fn = nullptr;
  HUD_XR_CHECK(xr, xrGetInstanceProcAddr(xr, name, &fn));
  return reinterpret_cast<Fn>(fn);
}

}  // namespace

Passthrough::Passthrough(XrInstance instance, XrSession session) : instance_(instance) {
  auto createPassthrough = load<PFN_xrCreatePassthroughFB>(instance, "xrCreatePassthroughFB");
  auto createLayer = load<PFN_xrCreatePassthroughLayerFB>(instance, "xrCreatePassthroughLayerFB");
  destroyPassthrough_ = load<PFN_xrDestroyPassthroughFB>(instance, "xrDestroyPassthroughFB");
  destroyLayer_ = load<PFN_xrDestroyPassthroughLayerFB>(instance, "xrDestroyPassthroughLayerFB");

  XrPassthroughCreateInfoFB info{XR_TYPE_PASSTHROUGH_CREATE_INFO_FB};
  info.flags = XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB;
  HUD_XR_CHECK(instance, createPassthrough(session, &info, &passthrough_));

  XrPassthroughLayerCreateInfoFB layerInfo{XR_TYPE_PASSTHROUGH_LAYER_CREATE_INFO_FB};
  layerInfo.passthrough = passthrough_;
  layerInfo.flags = XR_PASSTHROUGH_IS_RUNNING_AT_CREATION_BIT_FB;
  layerInfo.purpose = XR_PASSTHROUGH_LAYER_PURPOSE_RECONSTRUCTION_FB;
  HUD_XR_CHECK(instance, createLayer(session, &layerInfo, &layer_));
  HUD_INFO("passthrough running");
}

Passthrough::~Passthrough() {
  if (layer_) destroyLayer_(layer_);
  if (passthrough_) destroyPassthrough_(passthrough_);
}

const XrCompositionLayerBaseHeader* Passthrough::composition() {
  composition_ = {XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB};
  composition_.flags = XR_COMPOSITION_LAYER_BLEND_TEXTURE_SOURCE_ALPHA_BIT;
  composition_.layerHandle = layer_;
  return reinterpret_cast<const XrCompositionLayerBaseHeader*>(&composition_);
}

}  // namespace hud
