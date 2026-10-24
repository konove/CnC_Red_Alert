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

/* $Header: /CounterStrike/CREDITS.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : CREDITS.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : April 17, 1994 *
 *                                                                                             *
 *                  Last Update : March 13, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * CreditClass::AI -- Handles updating the credit display. *
 *   CreditClass::CreditClass -- Default constructor for the credit class
 *object.              * CreditClass::Graphic_Logic -- Handles the credit redraw
 *logic.                            *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/map/credits.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "absl/strings/str_format.h"
#include "base/fixed.h"
#include "base/strings/format.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "game/core/game_clock.h"
#include "game/ui/standard_colors.h"
#include "ra/ai/scenario.h"
#include "ra/assets/audio.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/tab.h"
#include "ra/map/world.h"
#include "ra/objects/house.h"
#include "ra/ui/dialog.h"

namespace ra {

/***********************************************************************************************
 * CreditClass::CreditClass -- Default constructor for the credit class object.
 **
 *                                                                                             *
 *    This is the constructor for the credit class object. It merely sets the
 *credit display   * state to null. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/13/1995 JLB : Created. *
 *=============================================================================================*/
CreditClass::CreditClass() = default;

/***********************************************************************************************
 * CreditClass::Graphic_Logic -- Handles the credit redraw logic. *
 *                                                                                             *
 *    This routine should be called whenever the main game screen is to be
 *updated. It will    * check to see if the credit display should be redrawn. If
 *so, it will redraw it.          *
 *                                                                                             *
 * INPUT:   forced   -- Should the credit display be redrawn regardless of
 *whether the redraw  * flag is set? This is typically the case when the screen
 *needs to be    * redrawn from scratch. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/13/1995 JLB : Created. *
 *=============================================================================================*/
void CreditClass::Graphic_Logic(PixelView& view, bool forced) {
  if (forced || IsToRedraw) {
    int xx = TheScreen().visible_view().width() - 240;

    /*
    ** Adjust the credits display to be above the sidebar for 640x400
    */
    xx += 160;

    /*
    **	Play a sound effect when the money display changes, but only if a sound
    **	effect was requested.
    */
    if (IsAudible) {
      if (IsUp) {
        PlaySoundEffect(VOC_MONEY_UP, Fixed(1, 2));
      } else {
        PlaySoundEffect(VOC_MONEY_DOWN, Fixed(1, 2));
      }
    }

    /*
    **	Display the new current value.
    */
    TabClass::Draw_Credits_Tab(view);
    const TextPrinter tab_text(
        view, {&ThePalettes().metal_scheme(), game::kTransparentBlack,
               FontType::kMetal12, TPF_CENTER | TPF_USE_GRAD_PAL});
    tab_text.Print(absl::StrFormat("%ld", Current), {xx, 0});

    if (TheScenario().mission_timer().IsRunning()) {
      int64_t secs =
          TheScenario().mission_timer().Remaining() / kTicksPerSecond;
      int64_t mins = secs / 60;
      const int64_t hours = mins / 60;
      secs %= 60;
      mins %= 60;

      /*
      **	Speak mission timer reminders.
      */
      VoxType vox = VOX_NONE;
      if (TheScenario().mission_timer().Remaining() == 1 * kTicksPerMinute) {
        vox = VOX_TIME_1;
      }
      if (TheScenario().mission_timer().Remaining() == 2 * kTicksPerMinute) {
        vox = VOX_TIME_2;
      }
      if (TheScenario().mission_timer().Remaining() == 3 * kTicksPerMinute) {
        vox = VOX_TIME_3;
      }
      if (TheScenario().mission_timer().Remaining() == 4 * kTicksPerMinute) {
        vox = VOX_TIME_4;
      }
      if (TheScenario().mission_timer().Remaining() == 5 * kTicksPerMinute) {
        vox = VOX_TIME_5;
      }
      if (TheScenario().mission_timer().Remaining() == 10 * kTicksPerMinute) {
        vox = VOX_TIME_10;
      }
      if (TheScenario().mission_timer().Remaining() == 20 * kTicksPerMinute) {
        vox = VOX_TIME_20;
      }
      if (TheScenario().mission_timer().Remaining() == 30 * kTicksPerMinute) {
        vox = VOX_TIME_30;
      }
      if (TheScenario().mission_timer().Remaining() == 40 * kTicksPerMinute) {
        vox = VOX_TIME_40;
      }
      if (vox != VOX_NONE) {
        Speak(vox);
        TheMap().FlasherTimer.Set(7);
      }

      if (hours) {
        tab_text.Print(base::FormatRuntime(TextString(TXT_TIME_FORMAT_HOURS),
                                           hours, mins, secs),
                       {400, 0});
      } else {
        tab_text.Print(base::FormatRuntime(TextString(TXT_TIME_FORMAT_NO_HOURS),
                                           mins, secs),
                       {400, 0});
      }
    }

    IsToRedraw = false;
    IsAudible = false;
  }
}

/***********************************************************************************************
 * CreditClass::AI -- Handles updating the credit display. *
 *                                                                                             *
 *    This routine handles the logic that controls the rate of credit change in
 *the credit     * display. It doesn't actually redraw the credit display, but
 *will flag it to be redrawn   * if it detects that a change is to occur. *
 *                                                                                             *
 * INPUT:   forced   -- Should the credit display immediately reflect the
 *current credit       * total for the player? This is usually desired when
 *initially loading   * a scenario or saved game. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 03/13/1995 JLB : Created. *
 *=============================================================================================*/
void CreditClass::AI(bool forced) {
  static int _last = 0;

  if (!forced && game::CurrentFrame() == _last) {
    return;
  }
  _last = static_cast<int>(game::CurrentFrame());

  Credits = ThePlayer()->Available_Money();

  /*
  **	Make sure that the credit counter doesn't drop below zero.
  */
  Credits = std::max(Credits, int64_t{0});

  if (TheScenario().mission_timer().IsRunning() ||
      TheScenario().mission_timer().HasTimeLeft()) {
    IsToRedraw = true;
    TheMap().Flag_To_Redraw(false);
  }

  if (Current == Credits) {
    return;
  }

  if (forced) {
    IsAudible = false;
    Current = Credits;
  } else {
    if (tick_delay_) {
      tick_delay_--;
    }
    if (tick_delay_) {
      return;
    }

    /*
    **	Determine the amount to change the display toward the
    **	desired value.
    */
    int adder = static_cast<int>(Credits - Current);

    if (adder > 0) {
      tick_delay_ = 1;
    } else {
      tick_delay_ = 3;
    }

    adder = std::abs(adder);
    adder /= 8;
    //		adder >>= 4;
    //		adder >>= 5;
    adder = std::clamp(adder, 1, 71 + 72);
    if (Current > Credits) {
      adder = -adder;
    }
    Current += adder;
    if (Current - adder != Current) {
      IsAudible = true;
      IsUp = adder > 0;
    }
  }
  IsToRedraw = true;
  TheMap().Flag_To_Redraw(false);
}

}  // namespace ra
