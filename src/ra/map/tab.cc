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

/* $Header: /CounterStrike/TAB.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : TAB.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 12/15/94 *
 *                                                                                             *
 *                  Last Update : September 20, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * TabClass::AI -- Handles player I/O with the tab buttons. *
 *   TabClass::Draw_It -- Displays the tab buttons as necessary. *
 *   TabClass::One_Time -- Performs one time initialization of tab handler
 *class.              * TabClass::Set_Active -- Activates a "filefolder tab"
 *button.                              * TabClass::TabClass -- Default construct
 *for the tab button class.                         *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/map/tab.h"

#include <cstddef>
#include <span>

#include "base/fixed.h"
#include "base/rect.h"
#include "engine/file/mix_archive.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "engine/window/keyboard.h"
#include "game/ui/standard_colors.h"
#include "ra/ai/scenario.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/shape_draw.h"
#include "ra/core/defines.h"
#include "ra/data/rules.h"
#include "ra/data/text_ids.h"
#include "ra/debug/debug_state.h"
#include "ra/editor/mapedit.h"
#include "ra/map/credits.h"
#include "ra/map/sidebar.h"
#include "ra/map/world.h"
#include "ra/net/queue.h"
#include "ra/ui/dialog.h"

namespace ra {

using engine::gfx::ShapeFlags;

std::span<const std::byte> TabClass::TabShape = {};

/***********************************************************************************************
 * TabClass::TabClass -- Default construct for the tab button class. *
 *                                                                                             *
 *    The default constructor merely sets the tab buttons to default
 *non-selected state.       *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/15/1994 JLB : Created. *
 *=============================================================================================*/
TabClass::TabClass() : FlasherTimer(0), MoneyFlashTimer(0) {}

/***********************************************************************************************
 * TabClass::Draw_It -- Displays the tab buttons as necessary. *
 *                                                                                             *
 *    This routine is called whenever the display is being redrawn (in some
 *fashion). The      * parameter can be used to force the tab buttons to redraw
 *completely. The default action  * is to only redraw if the tab buttons have
 *been explicitly flagged to be redraw. The      * result of this is the
 *elimination of unnecessary redraws.                                *
 *                                                                                             *
 * INPUT:   complete -- bool; Force redraw of the entire tab button graphics? *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/15/1994 JLB : Created. * 05/19/1995 JLB : New EVA style. *
 *=============================================================================================*/
#define EVA_WIDTH 80
#define TAB_HEIGHT 8
void TabClass::Draw_It(PixelView& view, bool complete) {
  SidebarClass::Draw_It(view, complete);

  if (TheDebugState().map_editor_active()) {
    return;
  }

  /*
  **	Redraw the top bar imagery if flagged to do so or if the entire display
  *needs *	to be redrawn.
  */
  if ((complete || IsTabToRedraw) && view.Lock()) {
    const int width = TheScreen().visible_view().width();
    const int rightx = width - 1;
    const int tab_height = TAB_HEIGHT * 2;

    view.FillRect(base::Rect{0, 0, width, tab_height}, game::kBlack);

    /*
    ** Use the new sidebar art for 640x400
    */
    CC_Draw_Shape(view, TabShape, 0, 0, 0, WINDOW_MAIN, ShapeFlags::kNone);
    Draw_Credits_Tab(view);
    view.DrawLine(0, tab_height - 2, rightx, tab_height - 2, game::kBlack);
    TextPrinter(view, {&ThePalettes().metal_scheme(), game::kTransparentBlack,
                       FontType::kMetal12, TPF_CENTER | TPF_USE_GRAD_PAL})
        .Print(TXT_TAB_BUTTON_CONTROLS, {EVA_WIDTH, 0});
    if (IsSidebarActive) {
    } else {
      CC_Draw_Shape(view, TabShape, 0, width - (EVA_WIDTH * 2), 0, WINDOW_MAIN,
                    ShapeFlags::kNone);
      TextPrinter(view, {&ThePalettes().color_remaps().at(PCOLOR_GREY),
                         game::kTransparentBlack, FontType::kMetal12,
                         TPF_NOSHADOW | TPF_CENTER | TPF_BRIGHT_COLOR})
          .Print(TXT_TAB_SIDEBAR, {width - EVA_WIDTH, 0});
    }

    view.Unlock();
  }
  Credits.Graphic_Logic(view, complete || IsTabToRedraw);
  IsTabToRedraw = false;
}

void TabClass::Draw_Credits_Tab(PixelView& view) {
  /*
  ** Use the new sidebar art for 640x400
  */
  CC_Draw_Shape(view, TabShape,
                TheMap().MoneyFlashTimer.Remaining() > 1 ? 8 : 6,
                (320 - EVA_WIDTH) * 2, 0, WINDOW_MAIN, ShapeFlags::kNone);

  if (TheScenario().mission_timer().IsRunning()) {
    const bool light = TheScenario().mission_timer().Remaining() <
                           kTicksPerMinute * TheRules().TimerWarning ||
                       TheMap().FlasherTimer.HasTimeLeft();
    CC_Draw_Shape(view, TabShape, light ? 4 : 2, 320, 0, WINDOW_MAIN,
                  ShapeFlags::kNone);
  }
}

void TabClass::Hilite_Tab(PixelView& view, int tab) {
  int xpos = 0;

  if (tab) {
    xpos = (320 - EVA_WIDTH) * 2;
  }

  /*
  ** Use the new sidebar art for 640x400
  */
  CC_Draw_Shape(view, TabShape, 1, xpos, 0, WINDOW_MAIN, ShapeFlags::kNone);
  ThePalettes().metal_scheme().Color = engine::gfx::PaletteIndex{128 + 6};
  TextPrinter(view, {&ThePalettes().metal_scheme(), game::kTransparentBlack,
                     FontType::kMetal12, TPF_CENTER | TPF_USE_GRAD_PAL})
      .Print(TXT_TAB_BUTTON_CONTROLS, {EVA_WIDTH, 0});
  ThePalettes().metal_scheme().Color = engine::gfx::PaletteIndex{128};
}

/***********************************************************************************************
 * TabClass::AI -- Handles player I/O with the tab buttons. *
 *                                                                                             *
 *    This routine is called every game tick and passed whatever key the player
 *has supplied.  * If the input selects a tab button, then the graphic gets
 *updated accordingly.            *
 *                                                                                             *
 * INPUT:   input -- The player's input character (might be mouse click). *
 *                                                                                             *
 *          x,y   -- Mouse coordinates at time of input. *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/15/1994 JLB : Created. * 12/31/1994 JLB : Uses mouse coordinate
 *parameters.                                        * 05/31/1995 JLB : Fixed to
 *handle mouse shape properly.                                    * 08/25/1995
 *JLB : Handles new scrolling option. *
 *=============================================================================================*/
void TabClass::AI(engine::window::InputEvent& event, int x, int y) {
  if (y >= 0 && y < TAB_HEIGHT * 2 &&
      x < TheScreen().visible_view().width() - 1 && x > 0) {
    bool ok = false;

    /*
    **	If the mouse is at the top of the screen, then the tab bars only work
    **	in certain areas. If the special scroll modification is not active, then
    **	the tabs never work when the mouse is at the top of the screen.
    */
    if (y > 0) {
      ok = true;
    }

    if (ok) {
      if (event.IsPress(engine::window::MouseButton::kLeft)) {
        int sel = -1;
        if (x < EVA_WIDTH * 2) {
          sel = 0;
        }
        if (sel >= 0) {
          Set_Active(sel);
          event = {};  // The tab used up the click.
        }
      }

      Override_Mouse_Shape(MOUSE_NORMAL, false);
    }
  }

  if (MoneyFlashTimer.Remaining() == 1) {
    IsTabToRedraw = true;
    Flag_To_Redraw(false);
  }

  Credits.AI();

  SidebarClass::AI(event, x, y);
}

/***********************************************************************************************
 * TabClass::Set_Active -- Activates a "filefolder tab" button. *
 *                                                                                             *
 *    This function is used to activate one of the file folder tab buttons that
 *appear at the  * top edge of the screen. *
 *                                                                                             *
 * INPUT:   select   -- The button to activate. 0 = left button, 1=next button,
 *etc.           *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 12/15/1994 JLB : Created. *
 *=============================================================================================*/
void TabClass::Set_Active(int select) {
  switch (select) {
    case 0:
      Queue_Options();
      break;

    case 1:
      TheMap().Activate(-1);
      break;

    default:
      break;
  }
}

/***********************************************************************************************
 * TabClass::One_Time -- Performs one time initialization of tab handler class.
 **
 *                                                                                             *
 *    This routine will perform any one time initializations of the tab handler
 *class. This    * typically includes the loading of the shapes that appear on
 *it.                          *
 *                                                                                             *
 * INPUT:   none *
 *                                                                                             *
 * OUTPUT:  none *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 09/20/1995 JLB : Created. *
 *=============================================================================================*/
void TabClass::One_Time() {
  SidebarClass::One_Time();
  TabShape = MixArchive::RetrieveData("TABS.SHP");
}

void TabClass::Flash_Money() {
  IsTabToRedraw = true;
  Flag_To_Redraw(false);
  MoneyFlashTimer.Set(7);
}

}  // namespace ra
