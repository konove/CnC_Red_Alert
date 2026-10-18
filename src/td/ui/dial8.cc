/*
**	Command & Conquer(tm)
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

/* $Header:   F:\projects\c&c\vcs\code\dial8.cpv   2.18   16 Oct 1995 16:51:32
 * JOE_BOSTIC  $ */
/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : DIAL8.CPP                                *
 *                                                                         *
 *                   Programmer : Bill Randolph                            *
 *                                                                         *
 *                   Start Date : February 6, 1995                         *
 *                                                                         *
 *                  Last Update : February 6, 1995   [BR]                  *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   Dial8Class::Action -- action routine for Dial8Class                   *
 *   Dial8Class::Dial8Class -- constructor for the facing dial             *
 *   Dial8Class::DrawIfNeeded -- render routine for Dial8Class  *
 *   Dial8Class::Get_Direction -- retrieves direction (0-255) of dial      *
 *   Dial8Class::Set_Direction -- sets current direction (0-255) of dial   *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

/***************************************************************************
 * Dial8Class::Dial8Class -- constructor for the facing dial               *
 *                                                                         *
 * INPUT:                                                                  *
 *      id            button ID                                            *
 *      x,y,w,h      dimensions in window-relative pixels                  *
 *      dir         numerical initial facing value (0-255); this is the    *
 *                  value returned by WWLIB Desired_Facing8()              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   11/16/1994 BR : Created.                                              *
 *=========================================================================*/
#include "td/ui/dial8.h"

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
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/ui/dialog.h"

namespace td {

Dial8Class::Dial8Class(int id, int x, int y, int w, int h, game::Direction dir)
    : game::ControlClass(id, x, y, w, h,
                         InputFlags::kLeftPress | InputFlags::kLeftHeld |
                             InputFlags::kLeftRelease,
                         true),
      FaceX(x + (w / 2)),
      FaceY(y + (h / 2)),
      Direction(dir),
      Facing(game::NearestFacing(Direction)),
      OldFacing(Facing) {
  /*
  **	Center coordinates.
  */

  /*
  **	Init directions.
  */

  /*
  **	Compute the drawing dimensions:  a 45-degree angle intersects a unity-
  **	radius circle at (.707,.707). Make the decorations 8/10 of the radius,
  **	and the line extend to 6/10 of the radius. Use Width/2 for x-radius,
  **	Height/2 for y-radius.
  */
  base::At(base::At(FacePoint, 0), 0) = FaceX;
  base::At(base::At(FacePoint, 0), 1) = FaceY - (h * 8 / 2 / 10);

  base::At(base::At(FacePoint, 1), 0) = FaceX + (w * 7 * 8 / 2 / 100);
  base::At(base::At(FacePoint, 1), 1) = FaceY - (h * 7 * 8 / 2 / 100);

  base::At(base::At(FacePoint, 2), 0) = FaceX + (w * 8 / 2 / 10);
  base::At(base::At(FacePoint, 2), 1) = FaceY;

  base::At(base::At(FacePoint, 3), 0) = FaceX + (w * 7 * 8 / 2 / 100);
  base::At(base::At(FacePoint, 3), 1) = FaceY + (h * 7 * 8 / 2 / 100);

  base::At(base::At(FacePoint, 4), 0) = FaceX;
  base::At(base::At(FacePoint, 4), 1) = FaceY + (h * 8 / 2 / 10);

  base::At(base::At(FacePoint, 5), 0) = FaceX - (w * 7 * 8 / 2 / 100);
  base::At(base::At(FacePoint, 5), 1) = FaceY + (h * 7 * 8 / 2 / 100);

  base::At(base::At(FacePoint, 6), 0) = FaceX - (w * 8 / 2 / 10);
  base::At(base::At(FacePoint, 6), 1) = FaceY;

  base::At(base::At(FacePoint, 7), 0) = FaceX - (w * 7 * 8 / 2 / 100);
  base::At(base::At(FacePoint, 7), 1) = FaceY - (h * 7 * 8 / 2 / 100);

  base::At(base::At(FaceLine, 0), 0) = FaceX;
  base::At(base::At(FaceLine, 0), 1) = FaceY - (h * 6 / 2 / 10);

  base::At(base::At(FaceLine, 1), 0) = FaceX + (w * 7 * 6 / 2 / 100);
  base::At(base::At(FaceLine, 1), 1) = FaceY - (h * 7 * 6 / 2 / 100);

  base::At(base::At(FaceLine, 2), 0) = FaceX + (w * 6 / 2 / 10);
  base::At(base::At(FaceLine, 2), 1) = FaceY;

  base::At(base::At(FaceLine, 3), 0) = FaceX + (w * 7 * 6 / 2 / 100);
  base::At(base::At(FaceLine, 3), 1) = FaceY + (h * 7 * 6 / 2 / 100);

  base::At(base::At(FaceLine, 4), 0) = FaceX;
  base::At(base::At(FaceLine, 4), 1) = FaceY + (h * 6 / 2 / 10);

  base::At(base::At(FaceLine, 5), 0) = FaceX - (w * 7 * 6 / 2 / 100);
  base::At(base::At(FaceLine, 5), 1) = FaceY + (h * 7 * 6 / 2 / 100);

  base::At(base::At(FaceLine, 6), 0) = FaceX - (w * 6 / 2 / 10);
  base::At(base::At(FaceLine, 6), 1) = FaceY;

  base::At(base::At(FaceLine, 7), 0) = FaceX - (w * 7 * 6 / 2 / 100);
  base::At(base::At(FaceLine, 7), 1) = FaceY - (h * 7 * 6 / 2 / 100);
}

/***************************************************************************
 * Dial8Class::Action -- activation function for Dial8Class                *
 *                                                                         *
 * INPUT:                                                                  *
 *      flags      the reason we're being called                           *
 *      key      the KN_number that was pressed                            *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      true = event was processed, false = event not processed            *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/06/1995 BR : Created.                                              *
 *=========================================================================*/
bool Dial8Class::Action(InputFlags flags, engine::window::KeyNumber& key,
                        base::Point event_position) {
  static int is_sel = 0;

  /*
  **	We might end up clearing the event bits. Make sure that the sticky
  **	process is properly updated anyway.
  */
  UpdateMouseCapture(flags);

  if (base::Any(flags & InputFlags::kLeftPress)) {
    is_sel = 1;
  }

  /*
  **	If left mouse is clicked or held, and the dial has changed its
  *direction, *	invoke the parent Action routine: *	Gadget::Action
  *handles Sticky processing, & sets IsToRepaint if any *	  flag bits are
  *set. *	ControlClass::Action handles OnPeerAction notification, and
  *substitues *	  'key' with the button ID if any flags are set, or 0 if no
  *flags are set
  */
  if (base::Any(flags & InputFlags::kLeftPress) ||
      (base::Any(flags & InputFlags::kLeftHeld) && is_sel)) {
    /*
    **	Get new dial position (0-255)
    */
    Direction = game::Direction8Toward(
        {FaceX, FaceY}, {game::TheMouse().x(), game::TheMouse().y()});

    /*
    **	Convert to Facing value (0-7).
    */
    Facing = game::NearestFacing(Direction);

    /*
    **	If it's moved, redraw.
    */
    if (Facing != OldFacing) {
      OldFacing = Facing;
      game::ControlClass::Action(flags, key, event_position);
      return true;
    }
    /*
     **	Dial hasn't moved; kill the event & return
     */
    key = engine::window::KN_NONE;
    game::ControlClass::Action(InputFlags::kNone, key, event_position);
    return true;
  }
  /*
   **	Otherwise, no events have occurred; kill the event if it's a
   *InputFlags::kLeftRelease, *	and return
   */
  if (base::Any(flags & InputFlags::kLeftRelease)) {
    key = engine::window::KN_NONE;
    is_sel = 0;
  }
  return game::ControlClass::Action(InputFlags::kNone, key, event_position);
}

/***************************************************************************
 * Dial8Class::DrawIfNeeded -- custom render routine for Dial8Class  *
 *                                                                         *
 * INPUT:                                                                  *
 *      forced      true = draw regardless of the current redraw flag state*
 *                                                                         *
 * OUTPUT:                                                                 *
 *      true = gadget was redrawn, false = wasn't                          *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/06/1995 BR : Created.                                              *
 *=========================================================================*/
bool Dial8Class::DrawIfNeeded(PixelView& view, bool forced) {
  /*
  **	Redraw if parent indicates a redraw is needed
  */
  if (game::ControlClass::DrawIfNeeded(view, forced)) {
    /*
    **	Hide the mouse.
    */

    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Hide();
    }

    /*
    **	Draw background & decorations.
    */
    Draw_Box(view, x(), y(), width(), height(), BOXSTYLE_GREEN_DOWN, true);
    for (const auto& i : FacePoint) {
      Draw_Box(view, base::At(i, 0) - 1, base::At(i, 1) - 1, 3, 3,
               BOXSTYLE_GREEN_RAISED, false);
    }

    /*
    **	Draw the hand & its shadow.
    */
    view.DrawLine(FaceX + 1, FaceY + 1,
                  base::At(base::At(FaceLine, static_cast<int>(Facing)), 0) + 1,
                  base::At(base::At(FaceLine, static_cast<int>(Facing)), 1) + 1,
                  kCcGreenShadow);
    view.DrawLine(FaceX, FaceY,
                  base::At(base::At(FaceLine, static_cast<int>(Facing)), 0),
                  base::At(base::At(FaceLine, static_cast<int>(Facing)), 1),
                  kCcGreenHighlight);

    /*
    **	Restore the mouse.
    */
    if (TheScreen().IsVisible(&view)) {
      game::TheMouse().Show();
    }

    return true;
  }

  return false;
}

/***************************************************************************
 * Dial8Class::Get_Direction -- retrieves direction (0-255) of dial        *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      Direction dial is pointing to                                        *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   11/17/1994 BR : Created.                                              *
 *=========================================================================*/
game::Direction Dial8Class::Get_Direction() const { return Direction; }

/***************************************************************************
 * Dial8Class::Set_Direction -- sets current direction (0-255) of dial     *
 *                                                                         *
 * INPUT:                                                                  *
 *      Direction to set dial to                                             *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   11/17/1994 BR : Created.                                              *
 *=========================================================================*/
void Dial8Class::Set_Direction(game::Direction dir) {
  Direction = dir;
  Facing = game::NearestFacing(Direction);
  OldFacing = Facing;
  FlagToRedraw();
}

}  // namespace td
