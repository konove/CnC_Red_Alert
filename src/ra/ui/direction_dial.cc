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

// DirectionDial, the eight-way facing dial the map editor shows for the
// selected unit or building.
//
// Originally DIAL8.CPP, written by Bill Randolph in 1994-95; the Red Alert copy
// of the file is credited to Joe L. Bostic, July 1996.

#include "ra/ui/direction_dial.h"

#include <iterator>

#include "base/array.h"
#include "base/flags.h"
#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/sim/direction.h"
#include "game/ui/control.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"

namespace ra {

namespace {

// Where each facing points on a unit circle, in tenths, north first and going
// clockwise to match Facing; y grows downward. A 45-degree angle meets the
// circle at (.707, .707), written as 7.
constexpr int kCompassTenths[8][2] = {{0, -10}, {7, -7}, {10, 0},  {7, 7},
                                      {0, 10},  {-7, 7}, {-10, 0}, {-7, -7}};

}  // namespace

DirectionDial::DirectionDial(const int id, const int x, const int y,
                             const int width, const int height,
                             const game::Direction initial_direction)
    : game::ControlClass(id, x, y, width, height,
                         InputFlags::kLeftPress | InputFlags::kLeftHeld |
                             InputFlags::kLeftRelease,
                         true),
      center_x_(x + (width / 2)),
      center_y_(y + (height / 2)),
      direction_(initial_direction),
      facing_(game::NearestFacing(direction_)) {
  // The decorations sit at 8/10 of the radius and the hand reaches 6/10 of
  // it, with Width/2 as the x radius and Height/2 as the y radius. Integer
  // division truncates toward zero, so this lands on the same pixels as the
  // original's 32 separate assignments.
  for (int facing = 0; facing < std::ssize(kCompassTenths); ++facing) {
    const auto& offset = base::At(kCompassTenths, facing);
    auto& point = base::At(decoration_points_, facing);
    point[0] = center_x_ + (width * offset[0] * 8 / 2 / 100);
    point[1] = center_y_ + (height * offset[1] * 8 / 2 / 100);
    auto& tip = base::At(hand_tips_, facing);
    tip[0] = center_x_ + (width * offset[0] * 6 / 2 / 100);
    tip[1] = center_y_ + (height * offset[1] * 6 / 2 / 100);
  }
}

bool DirectionDial::Action(const InputFlags flags,
                           engine::window::KeyNumber& key,
                           base::Point event_position) {
  // We might end up clearing the event bits. Make sure that the sticky
  // process is properly updated anyway: it is what makes this dial hold the
  // mouse from the press to the release.
  UpdateMouseCapture(flags);

  // Follow the mouse on a press, or while the button is held after a press on
  // the dial (HoldsMouse()); a drag that starts elsewhere must not turn it.
  if (base::Any(flags & InputFlags::kLeftPress) ||
      (base::Any(flags & InputFlags::kLeftHeld) && HoldsMouse())) {
    const game::Facing old_facing = facing_;
    // Get the new dial position, snapped to one of the eight directions.
    direction_ = game::Direction8Toward(
        {center_x_, center_y_}, {game::TheMouse().x(), game::TheMouse().y()});
    facing_ = game::NearestFacing(direction_);

    if (facing_ != old_facing) {
      // Report the change: ControlClass::Action notifies the peer, replaces
      // `key` with the button ID for the owner and asks for a redraw.
      game::ControlClass::Action(flags, key, event_position);
    } else {
      // The dial has not moved; kill the event so the owner sees nothing.
      // ControlClass::Action leaves `key` alone when given no flags, so it
      // has to be cleared here.
      key = engine::window::KN_NONE;
      game::ControlClass::Action(InputFlags::kNone, key, event_position);
    }
    return true;
  }
  // Otherwise nothing changed. A release ends the drag and is swallowed.
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    key = engine::window::KN_NONE;
  }
  return game::ControlClass::Action(InputFlags::kNone, key, event_position);
}

bool DirectionDial::DrawIfNeeded(PixelView& view, const bool forced) {
  // Redraw only if the parent says a redraw is needed.
  if (!game::ControlClass::DrawIfNeeded(view, forced)) {
    return false;
  }
  const RemapControlType* scheme = Get_Color_Scheme();

  // Hide the mouse while drawing on the visible page, so the software cursor
  // does not save and restore pixels the drawing is changing.
  const bool on_screen = TheScreen().IsVisible(&view);
  if (on_screen) {
    game::TheMouse().Hide();
  }

  // Draw the background and the eight decorations.
  Draw_Box(view, x(), y(), width(), height(), BOXSTYLE_DOWN, true);
  for (const auto& point : decoration_points_) {
    Draw_Box(view, point[0] - 1, point[1] - 1, 3, 3, BOXSTYLE_RAISED, false);
  }

  // Draw the hand's shadow one pixel down and right, then the hand.
  const auto& tip = base::At(hand_tips_, static_cast<int>(facing_));
  view.DrawLine(center_x_ + 1, center_y_ + 1, tip[0] + 1, tip[1] + 1,
                scheme->Shadow);
  view.DrawLine(center_x_, center_y_, tip[0], tip[1], scheme->Highlight);

  if (on_screen) {
    game::TheMouse().Show();
  }
  return true;
}

game::Direction DirectionDial::direction() const { return direction_; }

void DirectionDial::set_direction(const game::Direction direction) {
  direction_ = direction;
  facing_ = game::NearestFacing(direction_);
  FlagToRedraw();
}

}  // namespace ra
