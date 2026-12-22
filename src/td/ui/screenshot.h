// File: Screenshot_Key(), the screenshot on K the gadget list offers every
// key to.

#ifndef CNC_RED_ALERT_TD_UI_SCREENSHOT_H_
#define CNC_RED_ALERT_TD_UI_SCREENSHOT_H_

#include "engine/window/keyboard.h"

namespace td {

// For game::GadgetList::SetKeyHook(): on K, saves the visible page as the first
// free scrshtNN.pcx in the working directory. A build with the scenario editor
// always does so, a playtest build in developer mode, a release build never.
void Screenshot_Key(engine::window::KeyNumber key);

}  // namespace td

#endif  // CNC_RED_ALERT_TD_UI_SCREENSHOT_H_
