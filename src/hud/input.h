#pragma once

namespace hud {

// One frame of controller input, already reduced to HUD actions. Button
// fields are true only on the frame the button goes down.
struct InputEvents {
  bool menu = false;     // open/close the app selector
  bool select = false;   // selector: open highlighted app picture-in-picture
  bool confirm = false;  // selector: open in main view; otherwise swap main/PiP
  bool back = false;     // selector: cancel; otherwise close the top app
  bool hide = false;     // panic hide / unhide everything
  bool talk = false;     // push-to-talk: true while held, not just on press
  float stickX = 0;  // whichever stick is pushed further (selector aiming)
  float stickY = 0;
  float leftX = 0, leftY = 0;    // left thumbstick: pan
  float rightX = 0, rightY = 0;  // right thumbstick: zoom
};

}  // namespace hud
