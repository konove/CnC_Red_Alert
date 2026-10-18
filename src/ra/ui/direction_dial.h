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

// DirectionDial, an eight-way direction dial gadget.
//
// Originally DIAL8.H by Bill Randolph, February 1995.

#ifndef CNC_RED_ALERT_RA_UI_DIRECTION_DIAL_H_
#define CNC_RED_ALERT_RA_UI_DIRECTION_DIAL_H_

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/sim/direction.h"
#include "game/ui/control.h"
#include "ra/core/defines.h"

namespace ra {

// A round dial with eight decorations and a hand that the player turns by
// clicking or dragging with the left mouse button. The hand snaps to the eight
// facings. When it moves, the dial reports its button ID as the key, like any
// other control; the owner then reads the new direction with direction().
// The map editor uses it to set a unit's or building's facing.
class DirectionDial : public game::ControlClass {
 public:
  // Creates the dial with button ID `id` in the window-relative rectangle
  // `x`, `y`, `width`, `height` (pixels), pointing in `initial_direction`.
  DirectionDial(int id, int x, int y, int width, int height,
                game::Direction initial_direction);

  // Returns the direction the dial points in, 0-255. After the player turns
  // it, this is one of the eight snapped values Direction8Toward() returns.
  [[nodiscard]] game::Direction direction() const;
  // Points the dial in `direction`, 0-255, and schedules a redraw. Does
  // not report a change to the owner.
  void set_direction(game::Direction direction);

  // Draws the dial and its hand if a redraw is pending or `forced` is true.
  // Returns true if it drew.
  bool DrawIfNeeded(PixelView& view, bool forced = false) override;

 protected:
  // Turns the dial to follow the mouse while the left button is held after a
  // press on it. Reports a change in facing to the owner through `key`;
  // presses that leave the facing unchanged, and the release, are swallowed.
  // `flags` are the gadget event bits (InputFlags::kLeftPress, ...).
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;

 private:
  int center_x_;                   // x of the dial's centre, in window pixels
  int center_y_;                   // y of the dial's centre, in window pixels
  int decoration_points_[8][2]{};  // x, y of each decoration, by Facing
  int hand_tips_[8][2]{};          // x, y of the hand's tip, by Facing
  game::Direction direction_;      // direction the dial points in, 0-255
  game::Facing facing_;  // direction_ snapped to one of the eight facings
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_DIRECTION_DIAL_H_
