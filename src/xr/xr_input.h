#pragma once

#include <optional>

#include "core/math.h"
#include "hud/input.h"
#include "xr/xr_includes.h"

namespace hud {

// OpenXR action set mapping Touch (and simple) controllers to HUD actions.
//   Left Y / menu: selector    Right trigger: select    Right A: confirm
//   Right B: back              Left X: panic hide       Either stick: aim
//   With the selector closed, the trigger spots what the right controller
//   points at (see Spotter) and the focused app gets the sticks (map: left
//   pans, right up/down zooms).
// Hands (XR_EXT_hand_interaction): the right hand's aim ray points and a
// left-hand pinch acts as the trigger.
class XrInput {
 public:
  XrInput(XrInstance instance, XrSession session, bool handInteraction);
  ~XrInput();
  XrInput(const XrInput&) = delete;
  XrInput& operator=(const XrInput&) = delete;

  // Call once per frame while the session runs.
  InputEvents poll();
  // The right hand's pointing ray (controller or tracked hand) in `base`.
  std::optional<Pose> aim(XrSpace base, XrTime time) const;

 private:
  XrPath path(const char* s) const;
  XrPath left_ = XR_NULL_PATH, right_ = XR_NULL_PATH;
  XrAction createAction(const char* name, XrActionType type, bool perHand = false);
  void readStick(XrPath hand, float& x, float& y) const;
  bool pressed(XrAction action) const;
  bool held(XrAction action) const;

  XrInstance instance_;
  XrSession session_;
  XrActionSet set_ = XR_NULL_HANDLE;
  XrAction talk_ = XR_NULL_HANDLE;
  XrAction menu_ = XR_NULL_HANDLE, select_ = XR_NULL_HANDLE, confirm_ = XR_NULL_HANDLE,
           back_ = XR_NULL_HANDLE, hide_ = XR_NULL_HANDLE, stick_ = XR_NULL_HANDLE, aim_ = XR_NULL_HANDLE;
  XrSpace aimSpace_ = XR_NULL_HANDLE;
};

}  // namespace hud
