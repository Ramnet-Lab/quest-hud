#pragma once

#include "xr/xr_includes.h"

namespace hud {

// Full-view camera passthrough (XR_FB_passthrough): the real world (or the
// simulator's synthetic room) as the bottom composition layer.
class Passthrough {
 public:
  Passthrough(XrInstance instance, XrSession session);
  ~Passthrough();
  Passthrough(const Passthrough&) = delete;
  Passthrough& operator=(const Passthrough&) = delete;

  // Submit first so everything else draws over it.
  const XrCompositionLayerBaseHeader* composition();

 private:
  XrInstance instance_;
  XrPassthroughFB passthrough_ = XR_NULL_HANDLE;
  XrPassthroughLayerFB layer_ = XR_NULL_HANDLE;
  PFN_xrDestroyPassthroughFB destroyPassthrough_ = nullptr;
  PFN_xrDestroyPassthroughLayerFB destroyLayer_ = nullptr;
  XrCompositionLayerPassthroughFB composition_{XR_TYPE_COMPOSITION_LAYER_PASSTHROUGH_FB};
};

}  // namespace hud
