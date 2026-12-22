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

/* $Header: /CounterStrike/HELP.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : HELP.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 11/18/94 *
 *                                                                                             *
 *                  Last Update : September 22, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * HelpClass::Draw_Help -- Display the help message (if necessary).
 ** HelpClass::HelpClass -- Default constructor for the help processor. *
 *   HelpClass::Help_AI -- Handles the help text logic. * HelpClass::Help_Text
 *-- Assigns text as the current help text.                            *
 *   HelpClass::Init_Clear -- Sets help system to a known state. *
 *   HelpClass::Overlap_List -- Returns with offset list for cells under help
 *text.            * HelpClass::Scroll_Map -- Makes sure scrolling doesn't leave
 *text shards.                  * HelpClass::Set_Cost -- Initiates the second
 *line of help text showing item cost.          *
 *   HelpClass::Set_Tactical_Position -- Sets the position of the tactical map.
 ** HelpClass::Set_Tactical_Position -- Sets the tactical map position. *
 *   HelpClass::Set_Tactical_Position -- Sets the tactical map position. *
 *   HelpClass::Set_Text -- Determines the overlap list and draw coordinates. *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/map/help.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <span>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/sim/direction.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "ra/core/coord.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/map/tab.h"
#include "ra/ui/dialog.h"

namespace ra {

/*
**	This is the holding buffer for the text overlap list. This buffer must
*be in the near *	data segment. It will be filled in by the Set_Text()
*function.
*/
int16_t HelpClass::OverlapList[60] = {kRefreshEol};

const char* HelpClass::HelpText;

/***********************************************************************************************
 * HelpClass::HelpClass -- Default constructor for the help processor. *
 *                                                                                             *
 *    The help processor is initialized by this routine. It merely sets up the
 *help engine     * to the default state. The default state will not display any
 *help text. Call the         * Help_Text() function to enable help processing.
 **
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. *
 *=============================================================================================*/
HelpClass::HelpClass()
    :

      CountDownTimer(0) {}

/***********************************************************************************************
 * HelpClass::Init_Clear -- Sets help system to a known state. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/24/1994 JLB : Created. *
 *=============================================================================================*/
void HelpClass::Init_Clear() {
  TabClass::Init_Clear();

  Set_Text(TXT_NONE);
}

/***********************************************************************************************
 * HelpClass::Overlap_List -- Returns with offset list for cells under help
 *text.              *
 *                                                                                             *
 *    Use this routine to fetch an offset list for the cells under the text
 *displayed. If      * there is no text displayed, then the list will consist of
 *just the terminator code.      *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  Returns with a pointer to the offset list for the help text overlap.
 *The offset    * list is based on the tactical map upper left corner cell. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. *
 *=============================================================================================*/
std::span<const int16_t> HelpClass::Overlap_List() const {
  if (Text == TXT_NONE || CountDownTimer.HasTimeLeft()) {
    OverlapList[0] = kRefreshEol;
  }
  return OverlapList;
}

/***********************************************************************************************
 * HelpClass::Help_AI -- Handles the help text logic. *
 *                                                                                             *
 *    This routine handles tracking the mouse position to see if the mouse
 *remains stationary  * for the required amount of time. If the time requirement
 *has been met, then it flags     * the help system to display the help text the
 *next time the Draw_Help() function is       * called. *
 *                                                                                             *
 * INPUT:   key   -- Keyboard input code. *
 *                                                                                             *
 *          x,y   -- Mouse coordinates. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   This routine must be called once and only once per game frame (15
 *times per     * second). *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. * 12/31/1994 JLB : Uses mouse
 *coordinates as passed in.                                     *
 *=============================================================================================*/
void HelpClass::AI(engine::window::InputEvent& event, int x, int y) {
  if (CountDownTimer.IsFinished() && !IsRight && (x != X || y != Y)) {
    Help_Text(TXT_NONE);
  }

  /*
  **	Process the countdown timer only if it hasn't already expired and there
  *is *	a real help text message to display.
  */
  if (CountDownTimer.HasTimeLeft() && !HelpText && Text != TXT_NONE) {
    /*
    **	If the mouse has moved, then reset the timer since a moving mouse is not
    **	supposed to bring up the help text.
    */
    if (!IsRight && (X != x || Y != y)) {
      X = x;
      Y = y;
      CountDownTimer.Set(kHelpDelay);
      Help_Text(TXT_NONE);
    } else {
      /*
      **	If the delay has expired, then the text must be drawn. Build the
      *help text *	overlay list at this time. Better to do it now, when we
      *KNOW it is needed, then *	to do it earlier when it might not be
      *needed.
      */
      Set_Text(Text);
    }
  }

  TabClass::AI(event, x, y);
}

/***********************************************************************************************
 * HelpClass::Help_Text -- Assigns text as the current help text. *
 *                                                                                             *
 *    Use this routine to change the help text that will pop up if the cursor
 *isn't moved      * for the help delay duration. Call this routine as often as
 *desired.                      *
 *                                                                                             *
 * INPUT:   text  -- The text number for the help text to use. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. *
 *=============================================================================================*/
void HelpClass::Help_Text(int text, int x, int y,
                          engine::gfx::PaletteIndex /*color*/, bool quick) {
  if (text != Text) {
    /*
    **	If there is an existing text message, then flag the map to redraw the
    *underlying *	icons so that the text message is erased.
    */
    if (Text != TXT_NONE) {
      Refresh_Cells(Cell::Containing(TacticalCoord), OverlapList);
    }

    /*
    **	Record the position of the mouse. This recorded position will be used to
    *determine *	if the mouse has moved. A moving mouse prevents the help
    *text from popping up.
    */
    X = x;
    if (x == -1) {
      X = game::TheMouse().x();
    }
    Y = y;
    if (y == -1) {
      Y = game::TheMouse().y();
    }
    IsRight = y != -1 || x != -1;

    if (quick) {
      CountDownTimer.Set(1);
    } else {
      CountDownTimer.Set(kHelpDelay);
    }

    /*
    ** All help text prints in the same color for E3
    */
    Color = kHelpTextColor;
    Text = text;
    Cost = 0;
  }
}

/***********************************************************************************************
 * HelpClass::Draw_Help -- Display the help message (if necessary). *
 *                                                                                             *
 *    This function will print the help text if it thinks it should. The timer
 *and text        * message can control whether this occurs. If there is no help
 *text or the countdown timer * has not expired, then no text will be printed. *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. *
 *=============================================================================================*/
void HelpClass::Draw_It(PixelView& view, bool forced) {
  TabClass::Draw_It(view, forced);

  forced = false;  // TCTCTCTC
  if ((Text != TXT_NONE && (forced || CountDownTimer.IsFinished())) &&
      view.Lock()) {
    const TextPrinter help = TextPrinter::Plain(view, Color, game::kBlack,
                                                FontType::kMap, TPF_NOSHADOW);
    help.Print(Text, {DrawX, DrawY});
    const FontStyle font = TextFontStyle(FontType::kMap, TPF_NOSHADOW);
    const int font_height = FontMaxHeight(font);
    view.DrawRect(base::Rect{DrawX - 1, DrawY - 1, Width + 2, font_height + 2},
                  Color);

    if (Cost) {
      char buffer[15];
      absl::SNPrintF(buffer, sizeof(buffer), "$%d", Cost);
      const int width = StringPixelWidth(font, buffer);

      help.Print(buffer, {DrawX, DrawY + font_height});
      // The cost box shares its top edge with the bottom of the text box;
      // the black line opens the part of that edge the two have in common.
      view.DrawRect(
          base::Rect{DrawX - 1, DrawY + font_height, width + 2, font_height},
          Color);
      view.DrawLine(DrawX, DrawY + font_height,
                    DrawX + std::min(width, Width) - 1, DrawY + font_height,
                    game::kBlack);
    }
    view.Unlock();
  }
}

/***********************************************************************************************
 * HelpClass::Set_Text -- Determines the overlap list and draw coordinates. *
 *                                                                                             *
 *    This routine is used to build the overlap list -- used for icon
 *refreshing. It also      * determines if the text can fit on the screen and
 *makes adjustments so that it will.      *
 *                                                                                             *
 * INPUT:   text  -- The text number to set the help system to use. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 11/18/1994 JLB : Created. * 12/11/1994 JLB : Won't draw past
 *tactical map edges.                                      *
 *=============================================================================================*/
void HelpClass::Set_Text(int text) {
  if (text != TXT_NONE) {
    Text = text;
    Width = StringPixelWidth(TextFontStyle(FontType::kMap, TPF_NOSHADOW),
                             TextString(Text));
    if (IsRight) {
      DrawX = X - Width;
      DrawY = Y;
    } else {
      const int right = tactical_rect().right() - 6;
      const int bottom = tactical_rect().bottom() - 2;

      DrawX = X + kXOffset;
      DrawY = Y + kYOffset;
      if (DrawX + Width > right) {
        DrawX -= DrawX + Width - right;
      }
      if (DrawY + 20 > bottom) {
        DrawY -= DrawY + 20 - bottom;
      }
      DrawX = std::max(DrawX, TacPixelX + 1);
      DrawY = std::max(DrawY, TacPixelY + 1);
    }
    const std::vector<int16_t> offsets =
        CopyOffsetList(Text_Overlap_List(TextString(Text), DrawX - 1, DrawY));
    // Checks that the list fits before the copy.
    base::At(OverlapList, std::ssize(offsets)) = kRefreshEol;
    std::ranges::copy(offsets, OverlapList);
  }
}

/***********************************************************************************************
 * HelpClass::Scroll_Map -- Makes sure scrolling doesn't leave text shards. *
 *                                                                                             *
 *    This routine intercepts the map scrolling request and then makes sure that
 *if, in fact,  * the map is going to scroll, then reset and erase the help text
 *so that it doesn't        * mess up the display. *
 *                                                                                             *
 * INPUT:   facing   -- The direction to scroll (unused by this routine). *
 *                                                                                             *
 *          really   -- If the scroll is actually going to occur, rather than
 *just be examined * for legality, then this parameter will be true. If this
 *parameter is   * true, then the help text is reset. *
 *                                                                                             *
 * OUTPUT:  Returns if it can, or did, scroll in the requested direction. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/15/1994 JLB : Created. *
 *=============================================================================================*/
bool HelpClass::Scroll_Map(game::Direction facing, int& distance, bool really) {
  if (really) {
    Help_Text(TXT_NONE);
  }
  return TabClass::Scroll_Map(facing, distance, really);
}

/***********************************************************************************************
 * HelpClass::Set_Cost -- Initiates the second line of help text showing item
 *cost.            *
 *                                                                                             *
 *    Use this routine after the Help_Text() function to activate the second
 *line. The second  * line displays a cost. Typically, this is used by the
 *sidebar to display the cost of the  * specified item. *
 *                                                                                             *
 * INPUT:   cost  -- The cost to associate with this help text. If this value is
 *zero, then    * no second line is displayed, so don't pass in zero. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 01/09/1995 JLB : Created. *
 *=============================================================================================*/
void HelpClass::Set_Cost(int cost) { Cost = cost; }

/***********************************************************************************************
 * HelpClass::Set_Tactical_Position -- Sets the position of the tactical map. *
 *                                                                                             *
 *    This routine will set the position of the tactical map. At this class
 *level, it merely   * makes sure that the help text disappears when this
 *happens. The lower level classes      * actually change the map's position. *
 *                                                                                             *
 * INPUT:   coord -- The new coordinate to make the upper left corner of the
 *visible display.  *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/22/1995 JLB : Created. *
 *=============================================================================================*/
void HelpClass::Set_Tactical_Position(Coordinate coord) {
  if (TacticalCoord != coord) {
    Help_Text(TXT_NONE);
  }
  TabClass::Set_Tactical_Position(coord);
}

}  // namespace ra
