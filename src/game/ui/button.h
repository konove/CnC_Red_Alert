/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// Button, the logic the text, shape and check-box buttons share: pressed and
// raised, on and off, and a click that counts only when the left mouse button
// is released over the button.

#ifndef CNC_RED_ALERT_GAME_UI_BUTTON_H_
#define CNC_RED_ALERT_GAME_UI_BUTTON_H_

#include "base/point.h"
#include "base/rect.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"

namespace game {

// A button that behaves like a Windows push button. A left press over it
// captures the mouse until the button is released, showing it pressed while
// the mouse stays over it and raised while it is dragged off; the release
// reports the button's ID only if it happens over the button and ends a press
// that is still showing. Draws nothing itself: derived buttons draw
// is_pressed() and is_on() their own way.
//
// Example:
//   TextButtonClass shuffle(kShuffle, TXT_OFF, font, flags, position);
//   shuffle.set_toggles(true);  // Each click flips is_on().
//   buttons.Add(shuffle);
//   if (buttons.Input(view).key == engine::window::ButtonKey(kShuffle)) {
//     options.Set_Shuffle(shuffle.is_on());
//   }
class Button : public Control {
 public:
  // A sticky button reported as ButtonKey(`id`), over `region` of the screen,
  // in pixels, listening for left presses and releases. It starts raised and
  // off, and does not toggle until set_toggles(true).
  Button(int id, const base::Rect& region) noexcept;

  // Set is_on(), and flag the button to be redrawn.
  void TurnOn();
  void TurnOff();

  // Whether the button shows pressed down: the left button went down over it,
  // is still held, and the mouse is over it, or ShowPressed() said so.
  [[nodiscard]] bool is_pressed() const { return is_pressed_; }

  // Show the button pushed down or raised again, and flag it to be redrawn. A
  // dialog that triggers a button from the keyboard shows it pushed, as a
  // click would, and raises it once the action it stands for is over.
  void ShowPressed();
  void ShowRaised();

  // The on/off state, which some buttons draw differently (a check box's
  // check, the sidebar's repair and sell modes). A button that has no on/off
  // state ignores it.
  [[nodiscard]] bool is_on() const { return is_on_; }

  // Has a click flip is_on(). Without it, clicks leave is_on() alone and only
  // TurnOn() and TurnOff() change it.
  void set_toggles(const bool toggles) { toggles_ = toggles; }

 protected:
  // Shows the button pressed while the mouse holds it over the button and
  // raised when the mouse leaves; a call with no events in `flags` (the list
  // offers the gadget holding the mouse one each turn) does only that. A left
  // press shows it pressed, captures the mouse, erases `key` and returns true,
  // so no gadget beneath sees the press; the peer hears of none of it. A left
  // release raises it and, if it is over the button and ends a press that
  // still showed, flips is_on() if it toggles and reports ButtonKey(id())
  // through Control::Action(); otherwise the release is dropped. Returns what
  // Control::Action() does with what is left.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;

 private:
  // See is_pressed().
  bool is_pressed_ : 1 {false};

  // See is_on().
  bool is_on_ : 1 {false};

  // See set_toggles().
  bool toggles_ : 1 {false};
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_BUTTON_H_
