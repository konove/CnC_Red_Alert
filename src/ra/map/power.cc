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

/* $Header: /CounterStrike/POWER.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : POWER.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 12/15/94 *
 *                                                                                             *
 *                  Last Update : October 14, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * PowerClass::AI -- Process the power bar logic. *
 *   PowerClass::Draw_It -- Renders the power bar graphic. *
 *   PowerClass::Init_Clear -- Clears all the power bar variables. *
 *   PowerClass::One_Time -- One time processing for the power bar. *
 *   PowerClass::PowerButtonClass::Action -- Handles the mouse over the power
 *bar area.        * PowerClass::PowerClass -- Default constructor for the power
 *bar class.                    * PowerClass::Refresh_Cells -- Intercepts the
 *redraw logic to see if sidebar to redraw too. * PowerClass::Power_Height --
 *Given a value figure where it falls on bar                    *
 *   PowerClass::Flash_Power -- Flag the power bar to flash. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/map/power.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>

#include "base/array.h"
#include "base/fixed.h"  // IWYU pragma: keep (Fixed < int via operator<=>)
#include "base/point.h"
#include "base/rect.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "ra/assets/shape_draw.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/radar.h"
#include "ra/map/world.h"
#include "ra/objects/house.h"
#include "ra/ui/color_scheme.h"

namespace ra {

using engine::gfx::ShapeFlags;

/*
**	Points to the shape to use for the "desired" power level indicator.
*/
std::span<const std::byte> PowerClass::PowerShape;
std::span<const std::byte> PowerClass::PowerBarShape;

PowerClass::PowerButtonClass PowerClass::PowerButton;

/***********************************************************************************************
 * PowerClass::PowerClass -- Default constructor for the power bar class. *
 *                                                                                             *
 *    This is the default constructor for the power bar class. It doesn't really
 *do anything.  *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/20/1994 JLB : Created. *
 *=============================================================================================*/
PowerClass::PowerClass() : FlashTimer(0) {}

/***********************************************************************************************
 * PowerClass::Init_Clear -- Clears all the power bar variables. *
 *                                                                                             *
 *    This routine is called in preparation for the start of a scenario. The
 *power bar is      * initialized into the null state by this routine. As soon
 *as the scenario starts, the     * power bar will rise to reflect the actual
 *power output and drain.                        *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/07/1995 JLB : Created. *
 *=============================================================================================*/
void PowerClass::Init_Clear() {
  RadarClass::Init_Clear();
  RecordedDrain = -1;
  RecordedPower = -1;
  DesiredDrainHeight = 0;
  DesiredPowerHeight = 0;
  DrainHeight = 0;
  PowerHeight = 0;
  PowerBounce = 0;
  DrainBounce = 0;
  DrainDir = 0;
  PowerDir = 0;
  FlashTimer.Set(0);
}

/***********************************************************************************************
 * PowerClass::One_Time -- One time processing for the power bar. *
 *                                                                                             *
 * This routine is for code that truly only needs to be done once per game run.
 **
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/26/1994 JLB : Created. *
 *=============================================================================================*/
void PowerClass::One_Time() {
  RadarClass::One_Time();
  PowerButton.set_region(base::Rect{kPowerX * 2, kPowerY * 2,
                                    (kPowerWidth * 2) - 1, kPowerHeight * 2});
  PowerShape = MixArchive::RetrieveData("POWER.SHP");
  PowerBarShape = MixArchive::RetrieveData("POWERBAR.SHP");
}

/***********************************************************************************************
 * PowerClass::Draw_It -- Renders the power bar graphic. *
 *                                                                                             *
 *    This routine will draw the power bar graphic to the LogicPage. *
 *                                                                                             *
 * INPUT:   complete -- Should the power bar be redrawn even if it isn't
 *specifically flagged  * to do so? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/20/1994 JLB : Created. * 12/27/1994 JLB : Changes power bar
 *color depending on amount of power.                    *
 *=============================================================================================*/
void PowerClass::Draw_It(PixelView& view, bool complete) {
  static const int _modtable[] = {0, -1, 0, 1, 0, -1, -2, -1, 0, 1, 2, 1, 0};

  if ((complete || IsPowerToRedraw) && view.Lock()) {
    if (TheMap().IsSidebarActive) {
      IsPowerToRedraw = false;
      ShapeFlags flags = ShapeFlags::kNone;
      std::span<const unsigned char> remap;

      if (FlashTimer.Remaining() > 1 && (FlashTimer.Remaining() % 3) % 2 != 0) {
        flags = flags | ShapeFlags::kFading;
        remap = FadingRed;
      }

      CC_Draw_Shape(view, PowerBarShape, 0, 480, 176, WINDOW_MAIN, flags,
                    remap);

      /*
      ** Hires power strip is too big to fit into a shape so it is in two
      *parts
      */
      CC_Draw_Shape(view, PowerBarShape, 1, 480, 176 + 112, WINDOW_MAIN, flags,
                    remap);
      /*
      **	Determine how much the power production exceeds or falls short
      **	of power demands.
      */
      int bottom = (kPowerY + kPowerHeight - 1) * 2;
      int power_height =
          PowerHeight == DesiredPowerHeight
              ? PowerHeight + (base::At(_modtable, PowerBounce) * PowerDir)
              : PowerHeight;
      int drain_height =
          DrainHeight == DesiredDrainHeight
              ? DrainHeight + (base::At(_modtable, DrainBounce) * DrainDir)
              : DrainHeight;
      power_height = std::clamp(power_height, 0, kPowerHeight - 2);
      drain_height = std::clamp(drain_height, 0, kPowerHeight - 2);

      /*
      **	Draw the power output graphic on top of the power bar framework.
      */
      if (power_height) {
        engine::gfx::PaletteIndex color1{3};
        engine::gfx::PaletteIndex color2{4};

        if (ThePlayer()->Drain > ThePlayer()->Power) {
          color1 = engine::gfx::PaletteIndex{214};
          color2 = engine::gfx::PaletteIndex{211};
        }
        if (ThePlayer()->Drain > ThePlayer()->Power * 2) {
          color1 = engine::gfx::PaletteIndex{235};
          color2 = engine::gfx::PaletteIndex{230};
        }

        /*
        ** New power bar is in slightly different place
        **
        ** Old power bar was 107 pixels high. New bar is 153 pixels high.
        **
        ** ST - 5/2/96 11:23AM
        */
        // The clamp above allows 108, one more than the 107 this scales from,
        // so the result is held to the top tick. Power_Height() stops at 104
        // and the bounce adds 2 at most, so no game reaches it.
        constexpr int kScaleRows = 152 + 1;
        power_height =
            std::min(power_height * kScaleRows / (106 + 1), kScaleRows);
        drain_height =
            std::min(drain_height * kScaleRows / (106 + 1), kScaleRows);
        bottom = 350 + 1;

        // The heights are positions on the scale drawn beside the bar, whose
        // zero tick is the row `bottom` and whose top tick is `kScaleRows`
        // above it. The fill runs from the zero tick to the tick of its
        // height, both included, so it is `power_height + 1` rows.
        view.FillRect(base::Rect::FromCorners(490, bottom - power_height,
                                              490 + 1, bottom),
                      color2);
        view.FillRect(base::Rect::FromCorners(492, bottom - power_height,
                                              492 + 1, bottom),
                      color1);
      }

      /*
      **	Draw the power drain threshold marker.
      */
      CC_Draw_Shape(view, PowerShape, 0, (kPowerX * 2) + 2,
                    bottom - (drain_height + 4), WINDOW_MAIN, flags, remap);
    }
    view.Unlock();
  }
  RadarClass::Draw_It(view, complete);
}

/***********************************************************************************************
 * PowerClass::AI -- Process the power bar logic. *
 *                                                                                             *
 *    Use this routine to process the power bar logic. This consists of
 *animation effects.     *
 *                                                                                             *
 * INPUT:   input -- The player input value to be consumed or ignored as
 *appropriate.          *
 *                                                                                             *
 *          x,y   -- Mouse coordinate parameters to use. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/20/1994 JLB : Created. * 12/31/1994 JLB : Uses mouse coordinate
 *parameters.                                        *
 *=============================================================================================*/
void PowerClass::AI(engine::window::InputEvent& event, int x, int y) {
  if (TheMap().IsSidebarActive /*IsActive*/) {
    const int olddrain = DrainHeight;
    const int oldpower = PowerHeight;

    /*
    ** If the recorded power value has changed we need to adjust for
    ** it.
    */
    if (ThePlayer()->Power != RecordedPower) {
      DesiredPowerHeight = Power_Height(ThePlayer()->Power);
      RecordedPower = ThePlayer()->Power;
      PowerBounce = 12;
      if (PowerHeight > DesiredPowerHeight) {
        PowerDir = -1;
      } else if (PowerHeight < DesiredPowerHeight) {
        PowerDir = 1;
      } else {
        PowerBounce = 0;
      }
    }

    /*
    ** If the recorded drain value has changed we need to adjust for
    ** it.
    */
    if (ThePlayer()->Drain != RecordedDrain) {
      DesiredDrainHeight = Power_Height(ThePlayer()->Drain);
      RecordedDrain = ThePlayer()->Drain;
      DrainBounce = 12;
      if (DrainHeight > DesiredDrainHeight) {
        DrainDir = -1;
      } else if (DrainHeight < DesiredDrainHeight) {
        DrainDir = 1;
      } else {
        DrainBounce = 0;
      }
    }

    if (DrainBounce && DrainHeight == DesiredDrainHeight) {
      IsPowerToRedraw = true;
      Flag_To_Redraw(false);
      DrainBounce--;
    } else {
      /*
      ** If we need to move the drain height then do so.
      */
      if (DrainHeight != DesiredDrainHeight) {
        DrainHeight += DrainDir;
      }
    }

    if (PowerBounce && PowerHeight == DesiredPowerHeight) {
      IsPowerToRedraw = true;
      Flag_To_Redraw(false);
      PowerBounce--;
    } else {
      /*
      ** If we need to move the power height then do so.
      */
      if (PowerHeight != DesiredPowerHeight) {
        PowerHeight += PowerDir;
      }
    }

    if (olddrain != DrainHeight || oldpower != PowerHeight) {
      IsPowerToRedraw = true;
      Flag_To_Redraw(false);
    }

    /*
    **	Flag to redraw if the power bar flash effect has expired.
    */
    //		if (FlashTimer == 1) {
    if (FlashTimer.HasTimeLeft()) {
      IsPowerToRedraw = true;
      Flag_To_Redraw(false);
    }
  }
  RadarClass::AI(event, x, y);
}

/***********************************************************************************************
 * PowerClass::Refresh_Cells -- Intercepts the redraw logic to see if sidebar to
 *redraw too.   *
 *                                                                                             *
 *    This routine will examine a refresh list request and determine if the
 *sidebar would be   * affect. If so, it will flag the sidebar to be redrawn. *
 *                                                                                             *
 * INPUT:   cell  -- The cell that the offset list is base on. *
 *                                                                                             *
 *          list  -- The list of cell offset used to flag for redraw. If the
 *special sidebar   * affecting cell magic offset number is detected, the
 *sidebar is flagged    * for redraw and the magic offset is removed. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/01/1995 JLB : Created. *
 *=============================================================================================*/
void PowerClass::Refresh_Cells(Cell cell, std::span<const int16_t> list) {
  if (list.front() == kRefreshSidebar) {
    IsPowerToRedraw = true;
    Flag_To_Redraw(false);
  }
  RadarClass::Refresh_Cells(cell, list);
}

/***************************************************************************
 * PowerClass::Power_Height -- Given a value figure where it falls on bar  *
 *                                                                         *
 * INPUT:		int value - the value we are testing *
 *                                                                         *
 * OUTPUT:     int the height of the point that this value is on graph     *
 *                                                                         *
 * WARNINGS:   none                                                        *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/14/1995 PWG : Created.                                             *
 *=========================================================================*/
int PowerClass::Power_Height(int value) {
  const int num =
      value / kPowerStepLevel;   // figure out the initial num of DRAIN_VALUE's
  int retval = 0;                // currently there is no power

  /*
  ** Loop through the different hundreds figuring out the fractional piece
  ** of each.
  */
  for (int lp = 0; lp < num; lp++) {
    retval = retval + ((kPowerHeight - 2 - retval) / kPowerStepFactor);
    value -= kPowerStepLevel;
  }

  /*
  ** Adjust the retval to factor in the remainder
  */
  if (value) {
    retval = retval + ((kPowerHeight - 2 - retval) / kPowerStepFactor * value /
                       kPowerStepLevel);
  }

  retval = std::clamp(retval, 0, kPowerHeight - 2);
  return retval;
}

/***********************************************************************************************
 * PowerClass::PowerButtonClass::Action -- Handles the mouse over the power bar
 *area.          *
 *                                                                                             *
 *    This routine handles input on the power bar area. Since no input is used
 *for the power   * bar, this routine just pops up appropriate help text for the
 *power bar.                  *
 *                                                                                             *
 * INPUT:   flags    -- The event flags that triggered this action call. *
 *                                                                                             *
 *          key      -- The key code (if any) associated with the trigger event.
 **
 *                                                                                             *
 * OUTPUT:  Should further button processing be stopped? *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 08/07/1995 JLB : Created. *
 *=============================================================================================*/
bool PowerClass::PowerButtonClass::Action(InputFlags flags,
                                          engine::window::KeyNumber& key,
                                          base::Point event_position) {
  if (!TheMap().IsSidebarActive) {
    return false;
  }

  /*
  **	Force any help label to disappear when the mouse is held over the
  **	radar map.
  */
  TheMap().Override_Mouse_Shape(MOUSE_NORMAL);
  if (ThePlayer()->Power_Fraction() < 1 && ThePlayer()->Power > 0) {
    TheMap().Help_Text(TXT_POWER_OUTPUT_LOW, -1, -1, Get_Color_Scheme()->Color);
  } else {
    TheMap().Help_Text(TXT_POWER_OUTPUT, -1, -1, Get_Color_Scheme()->Color);
  }
  game::Gadget::Action(flags, key, event_position);
  return true;
}

/***********************************************************************************************
 * PowerClass::Flash_Power -- Flag the power bar to flash. *
 *                                                                                             *
 *    This will cause the power bar to display with a flash so as to draw
 *attention to         * itself. Typical use of this effect is when power is
 *low.                                 *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 10/14/1996 JLB : Created. *
 *=============================================================================================*/
void PowerClass::Flash_Power() {
  FlashTimer.Set(kTicksPerSecond);
  IsPowerToRedraw = true;
  Flag_To_Redraw(false);
}

}  // namespace ra
