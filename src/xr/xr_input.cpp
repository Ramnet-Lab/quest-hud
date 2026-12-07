#include "xr/xr_input.h"

#include <cstring>
#include <vector>

#include "core/log.h"

namespace hud {

XrInput::XrInput(XrInstance instance, XrSession session, bool handInteraction)
    : instance_(instance), session_(session) {
  XrActionSetCreateInfo setInfo{XR_TYPE_ACTION_SET_CREATE_INFO};
  std::strcpy(setInfo.actionSetName, "hud");
  std::strcpy(setInfo.localizedActionSetName, "HUD");
  HUD_XR_CHECK(instance_, xrCreateActionSet(instance_, &setInfo, &set_));

  menu_ = createAction("menu", XR_ACTION_TYPE_BOOLEAN_INPUT);
  select_ = createAction("select", XR_ACTION_TYPE_BOOLEAN_INPUT);
  confirm_ = createAction("confirm", XR_ACTION_TYPE_BOOLEAN_INPUT);
  back_ = createAction("back", XR_ACTION_TYPE_BOOLEAN_INPUT);
  hide_ = createAction("hide", XR_ACTION_TYPE_BOOLEAN_INPUT);
  talk_ = createAction("talk", XR_ACTION_TYPE_BOOLEAN_INPUT);
  left_ = path("/user/hand/left");
  right_ = path("/user/hand/right");
  stick_ = createAction("stick", XR_ACTION_TYPE_VECTOR2F_INPUT, true);
  aim_ = createAction("aim", XR_ACTION_TYPE_POSE_INPUT);

  struct Binding {
    XrAction action;
    const char* path;
  };
  auto suggest = [&](const char* profile, std::initializer_list<Binding> list) {
    std::vector<XrActionSuggestedBinding> b;
    for (const auto& e : list) b.push_back({e.action, path(e.path)});
    XrInteractionProfileSuggestedBinding s{XR_TYPE_INTERACTION_PROFILE_SUGGESTED_BINDING};
    s.interactionProfile = path(profile);
    s.countSuggestedBindings = static_cast<uint32_t>(b.size());
    s.suggestedBindings = b.data();
    const XrResult r = xrSuggestInteractionProfileBindings(instance_, &s);
    if (XR_FAILED(r)) HUD_WARN("bindings for %s rejected: %s", profile, xrResultString(instance_, r).c_str());
  };

  suggest("/interaction_profiles/oculus/touch_controller",
          {{menu_, "/user/hand/left/input/y/click"},
           {menu_, "/user/hand/left/input/menu/click"},
           {select_, "/user/hand/right/input/trigger/value"},
           {confirm_, "/user/hand/right/input/a/click"},
           {back_, "/user/hand/right/input/b/click"},
           {hide_, "/user/hand/left/input/x/click"},
           {talk_, "/user/hand/left/input/trigger/value"},
           {stick_, "/user/hand/left/input/thumbstick"},
           {stick_, "/user/hand/right/input/thumbstick"},
           {aim_, "/user/hand/right/input/aim/pose"}});
  suggest("/interaction_profiles/khr/simple_controller",
          {{menu_, "/user/hand/left/input/menu/click"},
           {select_, "/user/hand/right/input/select/click"},
           {back_, "/user/hand/right/input/menu/click"},
           {aim_, "/user/hand/right/input/aim/pose"}});
  if (handInteraction) {
    // Point with the right hand, pinch with the left to tag: pinching the
    // pointing hand would jerk the ray off the target.
    suggest("/interaction_profiles/ext/hand_interaction_ext",
            {{select_, "/user/hand/left/input/pinch_ext/value"},
             {aim_, "/user/hand/right/input/aim/pose"}});
  }

  XrSessionActionSetsAttachInfo attach{XR_TYPE_SESSION_ACTION_SETS_ATTACH_INFO};
  attach.countActionSets = 1;
  attach.actionSets = &set_;
  HUD_XR_CHECK(instance_, xrAttachSessionActionSets(session_, &attach));

  XrActionSpaceCreateInfo space{XR_TYPE_ACTION_SPACE_CREATE_INFO};
  space.action = aim_;
  space.poseInActionSpace.orientation.w = 1;
  HUD_XR_CHECK(instance_, xrCreateActionSpace(session_, &space, &aimSpace_));
}

XrInput::~XrInput() {
  if (aimSpace_) xrDestroySpace(aimSpace_);
  if (set_) xrDestroyActionSet(set_);  // destroys its actions too
}

std::optional<Pose> XrInput::aim(XrSpace base, XrTime time) const {
  XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
  get.action = aim_;
  XrActionStatePose state{XR_TYPE_ACTION_STATE_POSE};
  if (XR_FAILED(xrGetActionStatePose(session_, &get, &state)) || !state.isActive) return std::nullopt;
  XrSpaceLocation loc{XR_TYPE_SPACE_LOCATION};
  if (XR_FAILED(xrLocateSpace(aimSpace_, base, time, &loc))) return std::nullopt;
  constexpr XrSpaceLocationFlags kNeeded =
      XR_SPACE_LOCATION_ORIENTATION_VALID_BIT | XR_SPACE_LOCATION_POSITION_VALID_BIT;
  if ((loc.locationFlags & kNeeded) != kNeeded) return std::nullopt;
  const auto& p = loc.pose;
  return Pose{{p.position.x, p.position.y, p.position.z},
              {p.orientation.x, p.orientation.y, p.orientation.z, p.orientation.w}};
}

XrPath XrInput::path(const char* s) const {
  XrPath p = XR_NULL_PATH;
  HUD_XR_CHECK(instance_, xrStringToPath(instance_, s, &p));
  return p;
}

XrAction XrInput::createAction(const char* name, XrActionType type, bool perHand) {
  XrActionCreateInfo info{XR_TYPE_ACTION_CREATE_INFO};
  info.actionType = type;
  const XrPath hands[2] = {left_, right_};
  if (perHand) {  // lets poll() read each hand separately
    info.countSubactionPaths = 2;
    info.subactionPaths = hands;
  }
  std::strncpy(info.actionName, name, XR_MAX_ACTION_NAME_SIZE - 1);
  std::strncpy(info.localizedActionName, name, XR_MAX_LOCALIZED_ACTION_NAME_SIZE - 1);
  XrAction a = XR_NULL_HANDLE;
  HUD_XR_CHECK(instance_, xrCreateAction(set_, &info, &a));
  return a;
}

bool XrInput::pressed(XrAction action) const {
  XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
  get.action = action;
  XrActionStateBoolean s{XR_TYPE_ACTION_STATE_BOOLEAN};
  if (XR_FAILED(xrGetActionStateBoolean(session_, &get, &s))) return false;
  return s.isActive && s.changedSinceLastSync && s.currentState;
}

bool XrInput::held(XrAction action) const {
  XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
  get.action = action;
  XrActionStateBoolean s{XR_TYPE_ACTION_STATE_BOOLEAN};
  if (XR_FAILED(xrGetActionStateBoolean(session_, &get, &s))) return false;
  return s.isActive && s.currentState;
}

InputEvents XrInput::poll() {
  XrActiveActionSet active{set_, XR_NULL_PATH};
  XrActionsSyncInfo sync{XR_TYPE_ACTIONS_SYNC_INFO};
  sync.countActiveActionSets = 1;
  sync.activeActionSets = &active;
  // Returns XR_SESSION_NOT_FOCUSED (a success code) when unfocused: no input.
  if (xrSyncActions(session_, &sync) != XR_SUCCESS) return {};

  InputEvents e;
  e.menu = pressed(menu_);
  e.select = pressed(select_);
  e.confirm = pressed(confirm_);
  e.back = pressed(back_);
  e.hide = pressed(hide_);
  e.talk = held(talk_);

  readStick(left_, e.leftX, e.leftY);
  readStick(right_, e.rightX, e.rightY);
  const bool leftBigger = e.leftX * e.leftX + e.leftY * e.leftY >= e.rightX * e.rightX + e.rightY * e.rightY;
  e.stickX = leftBigger ? e.leftX : e.rightX;
  e.stickY = leftBigger ? e.leftY : e.rightY;
  return e;
}

void XrInput::readStick(XrPath hand, float& x, float& y) const {
  XrActionStateGetInfo get{XR_TYPE_ACTION_STATE_GET_INFO};
  get.action = stick_;
  get.subactionPath = hand;
  XrActionStateVector2f v{XR_TYPE_ACTION_STATE_VECTOR2F};
  if (XR_SUCCEEDED(xrGetActionStateVector2f(session_, &get, &v)) && v.isActive) {
    x = v.currentState.x;
    y = v.currentState.y;
  }
}

}  // namespace hud
