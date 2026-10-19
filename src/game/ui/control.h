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

// ControlClass, the gadget that GadgetList::Input() reports as a key: when it
// acts, Input() returns its ID wrapped in engine::window::ButtonKey().

#ifndef CNC_RED_ALERT_GAME_UI_CONTROL_H_
#define CNC_RED_ALERT_GAME_UI_CONTROL_H_

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"

namespace game {

// A gadget with an ID that reports its actions to the dialog loop as a
// pseudo-key, and an optional peer gadget it tells about them. Every button,
// slider, list and edit field derives from it; on its own it serves as an
// invisible region that catches clicks (a dialog's background, which closes
// the dialog when clicked outside its frame).
//
// Example:
//   ControlClass background(kButtonCancel, 0, 0, width, height,
//                           Gadget::InputFlags::kLeftPress);
//   buttons.Add(background);
//   if (buttons.Input(view).key == engine::window::ButtonKey(kButtonCancel)) {
//     ...
//   }
class ControlClass : public Gadget {
 public:
  // A control reported as ButtonKey(`id`) (see ID), over the `width` by
  // `height` pixel region whose top left corner is at `x`,`y` on the screen,
  // acting on the events in `flags`. A `sticky` one captures the mouse while
  // the left button is held after a press over it, as a Windows button does
  // (see Gadget::set_sticky()).
  ControlClass(int id, int x, int y, int width, int height,
               InputFlags flags = InputFlags::kLeftPress |
                                  InputFlags::kRightPress,
               bool sticky = false) noexcept;

  ~ControlClass() override = default;
  ControlClass(const ControlClass&) = delete;
  ControlClass& operator=(const ControlClass&) = delete;
  ControlClass(ControlClass&&) = delete;
  ControlClass& operator=(ControlClass&&) = delete;

  // Has `peer` told of every Action() call to this one, through its
  // OnPeerAction(), and drawn whenever this one is offered a draw, which is how
  // a list box follows its scroll bar while the bar holds the mouse and the
  // list gets no input of its own. Replaces any earlier peer; `peer` must
  // outlive this control or be replaced first.
  virtual void SetPeer(Gadget& peer);

  // Draws the peer if it is flagged, then answers as Gadget::DrawIfNeeded()
  // does. Two controls that are each other's peers would recurse here.
  bool DrawIfNeeded(PixelView& view, bool forced = false) override;

  // The number Input() reports as ButtonKey(ID) when this gadget acts. 0 means
  // none: the gadget still takes the event, but Input() reports KN_NONE.
  int ID;

  // Returns ID; GadgetList::Extract() finds a control by it.
  [[nodiscard]] int id() const override;

 protected:
  // Sets `key` to ButtonKey(ID) (KN_NONE for ID 0) when `flags` holds an
  // event; a call with no events, which a derived control makes to tell its
  // peer of a change it made itself (a slider dragged), leaves `key` alone.
  // Then tells the peer, which may replace `key`, and returns what
  // Gadget::Action() does.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;

  // The gadget SetPeer() named; nullptr when there is none.
  Gadget* peer_{nullptr};
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_CONTROL_H_
