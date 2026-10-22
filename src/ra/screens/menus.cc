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

/* $Header: /CounterStrike/MENUS.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : MENUS.CPP *
 *                                                                                             *
 *                   Programmer : Phil W. Gorrow *
 *                                                                                             *
 *                   Start Date : September 10, 1993 *
 *                                                                                             *
 *                  Last Update : Oct. 24, 1996 Victor Grippi *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * Main_Menu -- Menu processing *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/screens/menus.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <span>

#include "absl/strings/str_format.h"
#include "base/array.h"
#include "base/bit.h"
#include "base/fixed.h"
#include "base/numeric.h"
#include "base/point.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/text_window.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "engine/window/wait_ticks.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "ra/assets/compat.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/assets/theme.h"
#include "ra/core/defines.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/screens/credits_roll.h"
#include "ra/screens/expand.h"
#include "ra/screens/goptions.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/startup/init.h"
#include "ra/startup/version.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/text_button.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;

namespace {

// The font and flags every menu item prints with.
constexpr FontType kMenuTextFont = FontType::k8Point;
constexpr TextPrintType kMenuTextFlags = TPF_DROPSHADOW;

// The top-left corner, in pixels, of the window Do_Menu() draws its box in.
// The menu's own position is relative to it.
int MenuWindowX() {
  return base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowX);
}
int MenuWindowY() {
  return base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowY);
}

}  // namespace

/*****************************
**	Function prototypes
******************************/

static bool Coordinates_In_Region(int x, int y, int inx1, int iny1, int inx2,
                                  int iny2);
static int Select_To_Entry(int selection, uint32_t enabled_mask,
                           int start_bit);
static void Flash_Line(PixelView& view, const char* text, int xpix, int ypix,
                       engine::gfx::PaletteIndex nfgc,
                       engine::gfx::PaletteIndex hfgc,
                       engine::gfx::PaletteIndex bgc);

// X, Y, item width, items high, selected, normal color, selected color, zero.
static int menu_list[][8] = {
    {1, 3, 12, 3, 0, game::kWhite.value(), game::kPink.value(), 0},
};

static int MenuUpdate = 1;
static int MenuSkip;

// Converts a menu selection (0-based index of visible items) to the
// corresponding table entry index, skipping disabled entries.
//
// Example: enabled_mask = 0b1011, start_bit = 0
//   Bit positions:  3  2  1  0
//   Enabled:        1  0  1  1   (entries 0, 1, 3 enabled; entry 2 disabled)
//   Visible menu:  [0][1][2]     (3 visible items)
//
//   selection=0 -> entry_index=0 (first enabled)
//   selection=1 -> entry_index=1 (second enabled)
//   selection=2 -> entry_index=3 (third enabled, skips disabled entry 2)
static int Select_To_Entry(int selection, const uint32_t enabled_mask,
                           const int start_bit) {
  if (enabled_mask == 0xFFFFFFFFL) {
    return selection;  // All entries enabled, direct mapping.
  }

  // Count through enabled bits until we've passed 'selection' enabled entries.
  int entry_index = 0;
  while (selection) {
    if (enabled_mask & base::Bit<uint32_t>(entry_index + start_bit)) {
      selection--;
    }
    entry_index++;
  }

  // Skip any disabled entries at current position.
  while (!(enabled_mask & base::Bit<uint32_t>(entry_index + start_bit))) {
    entry_index++;
  }

  return entry_index;
}

/*=========================================================================*/
/*	FLASH_LINE:
 */
/*																									*/
/*		This routine will flash the line at the desired location for the
 */
/*	menu routine. It is way cool awesome!
 */
/*																									*/
/*	INPUTS:	char *text, int x position on line, int y position, char
 */
/*				normal foreground color, char hilight foreground
 * color, char 	*/
/*				background color
 */
/*	RETURNS:	none
 */
/*=========================================================================*/
static void Flash_Line(PixelView& view, const char* text, int xpix, int ypix,
                       const engine::gfx::PaletteIndex nfgc,
                       const engine::gfx::PaletteIndex hfgc,
                       const engine::gfx::PaletteIndex bgc) {
  const TextPrinter highlighted =
      TextPrinter::Plain(view, hfgc, bgc, FontType::k8Point, TPF_DROPSHADOW);
  const TextPrinter normal =
      TextPrinter::Plain(view, nfgc, bgc, FontType::k8Point, TPF_DROPSHADOW);
  for (int loop = 0; loop < 3; loop++) {
    game::TheMouse().Hide();
    highlighted.Print(text, {xpix, ypix});
    engine::window::WaitTicks(2);
    normal.Print(text, {xpix, ypix});
    game::TheMouse().Show();
    engine::window::WaitTicks(2);
  }
}

/*=========================================================================*/
/*	COORDINATES_IN_REGION:
 */
/*																									*/
/*		Test to see if a given pair of coordinates are within the given
 */
/*	rectangular region.
 */
/*																									*/
/*	INPUTS:	int x to be tested, int y to be tested, int left x pos,
 */
/*				int top y pos, int right x pos, int bottom y pos
 */
/*	RETURNS:	none
 */
/*=========================================================================*/
static bool Coordinates_In_Region(int x, int y, int inx1, int iny1, int inx2,
                                  int iny2) {
  return x >= inx1 && x <= inx2 && y >= iny1 && y <= iny2;
}

/*=========================================================================*/
/*	SETUP_EOB_MONITOR_MENU:
 */
/*																									*/
/*		This routine sets up the eye of the beholder monitor menu.
 */
/*																									*/
/*	INPUTS:	int the menu we are using, char *[] the array of text which
 */
/*				makes up the menu commands, long the info field,
 * int the			*/
/*				index into the field, int the number of lines to
 * skip.			*/
/*	RETURNS:	none
 */
/*=========================================================================*/
void Setup_Menu(PixelView& view, int menu, std::span<const char* const> text,
                uint32_t field, int index, int skip) {
  const auto menuptr =
      std::span(base::At(menu_list, menu)); /* get pointer to menu	*/
  const int menuy =
      MenuWindowY() + base::At(menuptr, kMenuy); /* get the absolute */
  const int menux =
      MenuWindowX() + base::At(menuptr, kMenux); /* coords of menu */
  const int item = Select_To_Entry(base::At(menuptr, kMselected), field, index);
  const int num = base::At(menuptr, kItemshigh);

  const int item_height =
      FontMaxHeight(TextFontStyle(kMenuTextFont, kMenuTextFlags));
  game::TheMouse().Hide();
  for (int lp = 0; lp < num; lp++) {
    const int idx = Select_To_Entry(lp, field, index);
    const int drawy = menuy + (lp * item_height) + (lp * skip);
    TextPrinter::Plain(
        view,
        engine::gfx::PaletteIndex::FromInt(
            base::At(menuptr, idx == item && MenuUpdate ? kHilite : kNormcol)),
        game::kTransparentBlack, FontType::k8Point, TPF_DROPSHADOW)
        .Print(base::At(text, base::ToSize(idx)), {menux, drawy});
    //		if ((idx==item) && (MenuUpdate ))
    //			Text_Print(text[base::ToSize(idx)], menux, drawy,
    //menuptr[kHilite],
    // TBLACK);
  }
  MenuSkip = skip;
  game::TheMouse().Show();
  game::TheKeyboard().Clear();
}

int Check_Menu(PixelView& view, int menu, std::span<const char* const> text,
               char* /*unused*/, uint32_t field, int index) {
  int drawy = 0;
  int item = 0;
  int idx = 0;

  // selection++;
  // /* get rid of warning	*/

  const auto menuptr =
      std::span(base::At(menu_list, menu)); /* get pointer to menu	*/
  const int maxitem = base::At(menuptr, kItemshigh) - 1; /* find max items */
  int newitem = item =
      base::At(menuptr, kMselected) % (maxitem + 1); /* find selected */
  int select = -1;                            /* no selection made		*/
  // The menu's items print in kMenuTextFont; see Setup_Menu().
  const FontStyle font = TextFontStyle(kMenuTextFont, kMenuTextFlags);
  const int menuskip =
      FontMaxHeight(font) + MenuSkip;         /* calc new font height	*/
  const int halfskip = MenuSkip / 2;          /* adjustment for menus	*/

  const int menuy =
      MenuWindowY() + base::At(menuptr, kMenuy); /* get the absolute */
  const int menux =
      MenuWindowX() + base::At(menuptr, kMenux); /* coords of menu */
  const engine::gfx::PaletteIndex normcol =
      engine::gfx::PaletteIndex::FromInt(base::At(menuptr, kNormcol));
  const engine::gfx::PaletteIndex litcol =
      engine::gfx::PaletteIndex::FromInt(base::At(menuptr, kHilite));

  /*
  **	Fetch a pending keystroke from the buffer if there is a keystroke
  **	present. If no keystroke is pending then simple mouse tracking will
  **	be done.
  */
  engine::window::InputEvent input_event;
  TheGameState().unknown_input() = {};
  if (game::TheKeyboard().Peek()) {
    input_event = game::TheKeyboard().Read();
  }
  // The key without its modifier bits; a release stays a release. A click is
  // handled below, not as a key.
  const engine::window::KeyNumber key =
      input_event.IsClick() ? engine::window::KN_NONE
                            : engine::window::WithoutModifiers(input_event.key);

  /*
  **	if we are using the mouse and it is installed, then find the mouse
  **	coordinates of the menu and if we are not somewhere on the menu get
  **	the heck outta here. If we are somewhere on the menu, then figure
  **	out the new selected item, and continue forward.
  */
  /* get menu coords from the menu structure as necessary */
  const int mx1 =
      MenuWindowX() + (base::At(menuptr, kMenux) * FontMaxWidth(font));
  const int my1 = MenuWindowY() + base::At(menuptr, kMenuy) -
                  halfskip; /*		from the menu		*/
  const int mx2 = mx1 + (base::At(menuptr, kItemwidth) * FontMaxWidth(font)) -
                  1; /*		structure as		*/
  const int my2 = my1 + (base::At(menuptr, kItemshigh) * menuskip) -
                  1; /*		necessary			*/

  const int tempy = game::TheMouse().y();
  if (Coordinates_In_Region(game::TheMouse().x(), tempy, mx1, my1, mx2, my2) &&
      MenuUpdate) {
    newitem = (tempy - my1) / menuskip;
  }

  // A click on an item selects it; any other click goes back to the caller.
  if (input_event.IsPress(engine::window::MouseButton::kLeft) ||
      input_event.IsPress(engine::window::MouseButton::kRight)) {
    if (Coordinates_In_Region(input_event.x, input_event.y, mx1, my1, mx2,
                              my2)) {
      newitem = (input_event.y - my1) / menuskip;
      select = newitem;
    } else {
      TheGameState().unknown_input() = input_event;
    }
  }

  switch (static_cast<int>(key)) {
    case KN_UP:            /* if the key moves up	*/
      newitem--;           /* 	new item up one	*/
      if (newitem < 0) {   /* if invalid new item	*/
        newitem = maxitem; /* put at list bottom	*/
      }
      break;
    case KN_DOWN:              /* if key moves down		*/
      newitem++;               /*		new item down one	*/
      if (newitem > maxitem) { /* if new item past 		*/
        newitem = 0;           /*		list end, clear	*/
      }
      break;
    case KN_HOME:  /* if top of list key 	*/
    case KN_PGUP:  /*		is selected then	*/
      newitem = 0; /*		new item = top		*/
      break;
    case KN_END:         /* if bottom of list is	*/
    case KN_PGDN:        /*		selected then		*/
      newitem = maxitem; /*		new item = bottom	*/
      break;

    /*
    **	Normal menu item select logic. Will flash line and exit with menu
    **	selection number.
    */
    case KN_RETURN: /* if a selection is 	*/
    case KN_SPACE:  /*		made with key		*/
    case KN_CENTER:
      select = newitem; /*		flag it made.		*/
      break;

    case 0:
      break;

    /*
    **	When no key was pressed or an unknown key was pressed, set the
    **	global record of the key and exit normally.
    **	EXCEPTION:	If the key matches the first letter of any of the
    **					menu entries, then presume it as a
    *selection of *					that entry.
    */
    default:
      for (idx = 0; idx < base::At(menuptr, kItemshigh); idx++) {
        if (toupper(*base::At(
                text, base::ToSize(Select_To_Entry(idx, field, index)))) ==
            toupper(engine::window::KeyBuffer::ToAscii(KeyCode(key)))) {
          newitem = select = idx;
          break;
        }
      }
      TheGameState().unknown_input() = {.key = key};
      break;
  }

  if (newitem != item) {
    game::TheMouse().Hide();
    idx = Select_To_Entry(item, field, index);
    drawy = menuy + (item * menuskip);
    TextPrinter::Plain(view, normcol, game::kTransparentBlack,
                       FontType::k8Point, TPF_DROPSHADOW)
        .Print(base::At(text, base::ToSize(idx)), {menux, drawy});
    idx = Select_To_Entry(newitem, field, index);
    drawy = menuy + (newitem * menuskip);
    TextPrinter::Plain(view, litcol, game::kTransparentBlack, FontType::k8Point,
                       TPF_DROPSHADOW)
        .Print(base::At(text, base::ToSize(idx)), {menux, drawy});
    game::TheMouse().Show(); /* resurrect the mouse	*/
  }

  if (select != -1) {
    idx = Select_To_Entry(select, field, index);
    game::TheMouse().Hide(); /* get rid of the mouse	*/
    drawy = menuy + (newitem * menuskip);
    Flash_Line(view, base::At(text, base::ToSize(idx)), menux, drawy, normcol,
               litcol, game::kTransparentBlack);
    game::TheMouse().Show();
    select = idx;
  }

  base::At(menuptr, kMselected) = newitem; /* update menu select	*/

  return select;
}

/***************************************************************************
 * Do_Menu -- Generic menu processor.                                      *
 *                                                                         *
 *    This helper function displays a menu of specified entries and waits  *
 *    for the player to make a selection. If a selection is made, then     *
 *    a whole number (starting at 0) is returned matching the entry        *
 *    selected. If ESC is pressed, then -1 is returned.                    *
 *                                                                         *
 * INPUT:   strings  -- A pointer to an array of pointers to text strings. *
 *                      Each entry in the list will be a menu entry that   *
 *                      can be selected.                                   *
 *                                                                         *
 *          blue     -- Should the special blue color be used to display   *
 *                      the menu?                                          *
 *                                                                         *
 * OUTPUT:  Returns with the cardinal number of the selected menu entry.   *
 *          If ESC was pressed, then -1 is returned.                       *
 *                                                                         *
 * WARNINGS:   none                                                        *
 *                                                                         *
 * HISTORY:                                                                *
 *   05/16/1994 JLB : Created.                                             *
 *=========================================================================*/
int Do_Menu(std::span<const char* const> strings, bool /*unused*/) {
  if (strings.empty()) {
    return -1;
  }
  PixelView& view = TheScreen().visible_view();
  game::TheKeyboard().Clear();

  /*
  **	Determine the number of entries in this string.
  */
  const auto end = std::ranges::find(strings, nullptr);
  const int count = static_cast<int>(end - strings.begin());
  strings = strings.first(static_cast<size_t>(count));
  if (strings.empty()) {
    return -1;
  }
  base::At(menu_list[0], kItemshigh) = count;

  /*
  **	Determine the width of the menu by finding the length of the
  **	longest menu entry.
  */
  const FontStyle font = TextFontStyle(kMenuTextFont, kMenuTextFlags);
  int length = 0;  // The width of the menu (in pixels).
  for (const char* text : strings) {
    length = std::max(length, StringPixelWidth(font, text));
  }
  length += 7;
  base::At(menu_list[0], kItemwidth) = length / 8;

  /*
  **	Adjust the window values to match the size of the
  **	specified menu.
  */
  base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowWidth) =
      (base::At(menu_list[0], kItemwidth) + 2) * 8;
  base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowX) =
      (19 - (length / 16)) * 8;
  base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowY) =
      174 - (base::At(menu_list[0], kItemshigh) * FontLineHeight(font));
  base::At(WindowList[static_cast<int>(WINDOW_MENU)], kWindowHeight) =
      (base::At(menu_list[0], kItemshigh) * FontMaxHeight(font)) + 5 /*11*/;

  /*
  **	Display the menu.
  */
  game::TheMouse().Show();
  Window_Box(view, WINDOW_MENU, BOXSTYLE_RAISED);
  Setup_Menu(view, 0, strings, 0xFFFFL, 0, 0);

  game::TheKeyboard().Clear();
  int selection = -1;  // Selection from user.
  TheGameState().unknown_input() = {};
  while (selection == -1) {
    ServiceRealTime();
    selection = Check_Menu(view, 0, strings, nullptr, 0xFFL, 0);
    if (!TheGameState().unknown_input().IsEmpty()) {
      break;
    }
  }
  game::TheKeyboard().Clear();
  game::TheMouse().Hide();

  TheScreen().hidden_view().BlitTo(TheScreen().visible_view());
  // WindowList[static_cast<int>(WINDOW_MAIN)][2] =
  // visible_view.width();//BG
  TheMap().Flag_To_Redraw(true);
  return selection;
}

/***************************************************************************
 * Main_Menu -- Menu processing                                            *
 *                                                                         *
 * INPUT:                                                                  *
 *		none.
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		index of item selected, -1 if time out
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   05/17/1995 BRR : Created.                                             *
 *=========================================================================*/
int Main_Menu(int32_t /*unused*/) {
  /*
  **	Dialog & button dimensions
  */
  const int d_dialog_w = 304;
  const int d_dialog_h = 200;
  const int d_dialog_x = 170;
  const int d_dialog_y = 150;

  const int d_start_w = 236;
  const int d_start_h = 18;
  const int d_start_x = 204;

  const int d_load_w = 236;
  const int d_load_h = 18;
  const int d_load_x = 204;

  const int d_multi_w = 236;
  const int d_multi_h = 18;
  const int d_multi_x = 204;

  const int d_intro_w = 236;
  const int d_intro_h = 18;
  const int d_intro_x = 204;

  const int d_exit_w = 236;  // changed value to 118 V.Grippi
  const int d_exit_h = 18;
  const int d_exit_x = 204;  // Added V.Grippi

  int starty = d_dialog_y + 24;

  // Denzil 5/1/98 - No internet play
  static const int max_buttons = 7;

  /*
  **	Button enumerations:
  */
  //	Enums in Select_Game() must match order of buttons in Main_Menu().
  constexpr int kButtonExpand = 100;  //	(CS)
  constexpr int kButtonExpandAm = 101;
  constexpr int kButtonStart = 102;
  constexpr int kButtonLoad = 103;
  constexpr int kButtonMulti = 104;
  constexpr int kButtonIntro = 105;
  constexpr int kButtonExit = 106;

  /*
  **	Dialog variables:
  */
  const bool bExpansionCS = Expansion_CS_Present();
  const bool bExpansionAM = Expansion_AM_Present();
  int retval = 0;    // return value
  int curbutton = 0;
  TextButton* buttons[7];

  /*
  **	Buttons
  */
  game::GadgetList commands;  // the button list

  int ystep = 28;
  if (bExpansionCS) {
    if (bExpansionAM) {
      ystep = 24;
    } else {
      ystep = 26;
    }
  } else if (bExpansionAM) {
    ystep = 26;
  }

  TextButton expandbtnCS(kUiSkin, kButtonExpand, TXT_WOL_CS_MISSIONS,
                         kButtonFont, kButtonFlags,
                         base::Point{d_start_x, starty}, d_start_w, d_start_h);
  if (bExpansionCS) {
    starty += ystep;
  }
  TextButton expandbtnAM(kUiSkin, kButtonExpandAm, TXT_WOL_AM_MISSIONS,
                         kButtonFont, kButtonFlags,
                         base::Point{d_start_x, starty}, d_start_w, d_start_h);
  if (bExpansionAM) {
    starty += ystep;
  }

  TextButton startbtn(kUiSkin, kButtonStart, TXT_START_NEW_GAME, kButtonFont,
                      kButtonFlags, base::Point{d_start_x, starty}, d_start_w,
                      d_start_h);
  starty += ystep;

  TextButton loadbtn(kUiSkin, kButtonLoad, TXT_LOAD_MISSION, kButtonFont,
                     kButtonFlags, base::Point{d_load_x, starty}, d_load_w,
                     d_load_h);
  starty += ystep;

  TextButton multibtn(kUiSkin, kButtonMulti, TXT_MULTIPLAYER_GAME, kButtonFont,
                      kButtonFlags, base::Point{d_multi_x, starty}, d_multi_w,
                      d_multi_h);
  starty += ystep;

  TextButton introbtn(kUiSkin, kButtonIntro, TXT_INTRO, kButtonFont,
                      kButtonFlags, base::Point{d_intro_x, starty}, d_intro_w,
                      d_intro_h);
  starty += ystep;

  TextButton exitbtn(kUiSkin, kButtonExit, TXT_EXIT_GAME, kButtonFont,
                     kButtonFlags, base::Point{d_exit_x, starty}, d_exit_w,
                     d_exit_h);

  /*
  **	Initialize
  */
  if (TheGameState().required_cd() != -2) {
    TheGameState().required_cd() = -1;
    Force_CD_Available(TheGameState().required_cd());
  }
  PixelView& view = TheScreen().visible_view();
  game::TheKeyboard().Clear();

  /*
  **	Create the list
  */
  commands.Add(startbtn);
  if (bExpansionCS) {
    commands.Add(expandbtnCS);
  }
  if (bExpansionAM) {
    commands.Add(expandbtnAM);
  }
  commands.Add(loadbtn);
  commands.Add(multibtn);
  commands.Add(introbtn);
  commands.Add(exitbtn);

  /*
  **	Fill array of button ptrs
  */
  if (bExpansionCS) {
    curbutton = 0;
  } else if (bExpansionAM) {
    curbutton = 1;
  } else {
    curbutton = 2;
  }

  base::At(buttons, 0) = &expandbtnCS;
  base::At(buttons, 1) = &expandbtnAM;
  base::At(buttons, 2) = &startbtn;
  base::At(buttons, 3) = &loadbtn;
  base::At(buttons, 4) = &multibtn;
  base::At(buttons, 5) = &introbtn;
  base::At(buttons, 6) = &exitbtn;

  base::At(buttons, curbutton)->TurnOn();

  game::TheKeyboard().Clear();

  const Fixed saved_score_volume = TheOptions().ScoreVolume;
  if (saved_score_volume == 0) {
    TheOptions().Set_Score_Volume(Fixed(4, 10), false);
  }
  TheTheme().Play_Song(THEME_INTRO);

  /*
  **	Main Processing Loop.
  */
  bool display = true;
  bool process = true;
  while (process) {

    /*
    **	If timeout expires, bail
    */
    //		if (timeout && SystemTicks() - starttime > timeout) {
    //			retval = -1;
    //			process = false;
    //		}

    /*
    **	Invoke game callback.
    */
    ServiceRealTime();

    /*
    **	Refresh display if needed.
    */
    if (display) {
      /*
      **	Load the background picture.
      */
      Load_Title_Page();
      ThePalettes().title_palette().Set();

      /*
      **	Display the title and text overlay for the menu.
      */
      PixelView& hidden = TheScreen().hidden_view();
      //			Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w,
      // d_dialog_h); 			Draw_Caption (TXT_NONE, d_dialog_x,
      // d_dialog_y, d_dialog_w);
      commands.DrawAll(hidden);
      TextPrinter(hidden, {Get_Color_Scheme(), game::kTransparentBlack,
                           FontType::kEditor, TPF_NOSHADOW | TPF_RIGHT})
          .Print(absl::StrFormat("V%s", Version_Name()),
                 {d_dialog_x + d_dialog_w - 36, d_dialog_y + d_dialog_h - 10});

      /*
      **	Copy the menu to the visible page.
      */
      game::TheMouse().Hide();
      hidden.BlitTo(view);
      game::TheMouse().Show();

      display = false;
    }

    /*
    **	Get and process player input.
    */
    const engine::window::InputEvent input_event = commands.Input(view);
    const engine::window::KeyNumber input = input_event.key;

    // A click on the logo shows who made the game; a Shift-click in the top
    // right corner starts the ant missions.
    if (input_event.IsPress(engine::window::MouseButton::kLeft)) {
      if (Coordinates_In_Region(input_event.x, input_event.y, 18, 20, 158,
                                48)) {
        ShowCredits();
        display = true;
        TheTheme().Play_Song(THEME_INTRO);
      } else if (Is_Counterstrike_Installed() &&
                 engine::window::IsShiftDown() &&
                 Coordinates_In_Region(input_event.x, input_event.y, 520, 0,
                                       640, 100)) {
        TheWorld().ants_enabled() = true;
        process = false;
        retval = 2;  //	To match SEL_START_NEW_GAME
      }
    }

    /*
    **	Dispatch the input to be processed.
    */
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonExpand):
      case engine::window::ButtonKey(kButtonExpandAm):
      case engine::window::ButtonKey(kButtonStart):
      case engine::window::ButtonKey(kButtonLoad):
      case engine::window::ButtonKey(kButtonMulti):
      case engine::window::ButtonKey(kButtonIntro):
      case engine::window::ButtonKey(kButtonExit):
        retval = (input & 0x7FFF) - kButtonExpand;
        process = false;
        break;

      case KN_UP:
        base::At(buttons, curbutton)->TurnOff();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton--;
        switch (curbutton) {
          case -1:
            curbutton = max_buttons - 1;
            break;
          case 0:
            if (!bExpansionCS) {
              curbutton = max_buttons - 1;
            }
            break;
          case 1:
            if (!bExpansionAM) {
              if (bExpansionCS) {
                curbutton = 0;
              } else {
                curbutton = max_buttons - 1;
              }
            }
            break;
          default:
            break;
        }
        base::At(buttons, curbutton)->TurnOn();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_DOWN:
        base::At(buttons, curbutton)->TurnOff();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton++;
        if (curbutton == max_buttons) {
          if (bExpansionCS) {
            curbutton = 0;
          } else if (bExpansionAM) {
            curbutton = 1;
          } else {
            curbutton = 2;
          }
        } else if (curbutton == 1 && !bExpansionAM) {
          curbutton = 2;
        }
        base::At(buttons, curbutton)->TurnOn();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_RETURN:
        base::At(buttons, curbutton)->ShowPressed();
        base::At(buttons, curbutton)->DrawIfNeeded(view, true);
        retval = curbutton;
        process = false;
        break;

      default:
        break;
    }
  }

  TheOptions().Set_Score_Volume(saved_score_volume, false);

  return retval;
}

}  // namespace ra
