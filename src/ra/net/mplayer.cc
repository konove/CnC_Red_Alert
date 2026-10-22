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

/* $Header: /CounterStrike/MPLAYER.CPP 3     3/13/97 2:06p Steve_tall $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : MPLAYER.CPP *
 *                                                                                             *
 *                   Programmer : Bill Randolph *
 *                                                                                             *
 *                   Start Date : April 14, 1995 *
 *                                                                                             *
 *                  Last Update : November 30, 1995 [BRR] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * Select_MPlayer_Game -- prompts user for NULL-Modem, Modem, or
 *Network game                * Clear_Listbox -- clears the given list box *
 *   Computer_Message --
 *"sends" a message from the computer                                   *
 *   Garble_Message -- "garbles" a message * Surrender_Dialog -- Prompts user
 *for surrendering                                         * Abort_Dialog --
 *Prompts user for confirmation on aborting the mission
 **
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/net/mplayer.h"

#include "absl/log/check.h"
#include "base/array.h"
#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/net/ipxmgr.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "ra/assets/installation.h"
#include "ra/assets/palette.h"
#include "ra/assets/palettes.h"
#include "ra/assets/screen.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/editor/mapedit.h"
#include "ra/map/world.h"
#include "ra/net/network.h"
#include "ra/net/nulldlg.h"
#include "ra/net/session.h"
#include "ra/startup/conquer.h"
#include "ra/startup/init.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"
#include "ra/wol/wolstrng.h"

namespace ra {

using enum engine::window::KeyNumber;

/***********************************************************************************************
 * Select_MPlayer_Game -- prompts user for NULL-Modem, Modem, or Network game *
 *                                                                                             *
 * INPUT: * none. *
 *                                                                                             *
 * OUTPUT: * GAME_NORMAL, GAME_MODEM, etc. *
 *                                                                                             *
 * WARNINGS: * none. *
 *                                                                                             *
 * HISTORY: * 02/14/1995 BR : Created. *
 *=============================================================================================*/
GameType Select_MPlayer_Game() {
  //------------------------------------------------------------------------
  //	Dialog & button dimensions
  //------------------------------------------------------------------------
  const int d_dialog_w = 380;
  //	The Westwood Online button makes the dialog taller, and it recentres
  //	rather than keeping the fixed y the smaller one used.
  int d_dialog_h = config::kWolapiEnabled ? 178 : 156;  //	ajw
  const int d_dialog_y = config::kWolapiEnabled ? (510 - d_dialog_h) / 2 : 180;
  const int d_dialog_x = (640 - d_dialog_w) / 2;
  const int d_dialog_cx = d_dialog_x + (d_dialog_w / 2);

  const int d_txt6_h = 14;
  const int d_margin = 14;

  const int d_modemserial_w = 160;
  const int d_modemserial_h = 18;
  const int d_modemserial_x = d_dialog_cx - (d_modemserial_w / 2);
  const int d_modemserial_y = d_dialog_y + d_margin + d_txt6_h + d_margin;

  const int d_skirmish_w = 160;
  const int d_skirmish_h = 18;
  const int d_skirmish_x = d_dialog_cx - (d_skirmish_w / 2);
  const int d_skirmish_y = d_modemserial_y + d_modemserial_h + 4;

  const int d_ipx_w = 160;
  const int d_ipx_h = 18;
  const int d_ipx_x = d_dialog_cx - (d_ipx_w / 2);
  const int d_ipx_y = d_skirmish_y + d_skirmish_h + 4;

  //	ajw 7/2/98 - added button
  const int d_wol_w = 160;
  const int d_wol_h = 18;
  const int d_wol_x = d_dialog_cx - (d_wol_w / 2);
  const int d_wol_y = d_ipx_y + d_ipx_h + 4;

  const int d_cancel_w = 120;
  const int d_cancel_h = 18;
  const int d_cancel_x = d_dialog_cx - (d_cancel_w / 2);
  int d_cancel_y = config::kWolapiEnabled ? d_wol_y + d_wol_h + d_margin
                                          : d_ipx_y + d_ipx_h + d_margin;

  //------------------------------------------------------------------------
  //	Button enumerations:
  //------------------------------------------------------------------------
  constexpr int kButtonModemserial = 100;
  constexpr int kButtonSkirmish = 101;
  constexpr int kButtonIpx = 102;
  constexpr int kButtonWol = 103;  //	ajw
  constexpr int kButtonCancel = 104;
  //	BUTTON_WOL keeps its slot either way; the pointer stays null when
  //	the button is not built.
  constexpr int kNumOfButtons = 5;  //	ajw

  // Sampled once: the button list, its length and the cancel-button fixup
  // below all have to agree on how many buttons this dialog has.
  const bool has_ipx = TheNetwork().ipx().Is_IPX();
  //	The IPX and Westwood Online buttons are each present or not; the count
  //	drives keyboard navigation, so it has to match what was actually built.
  const int num_of_buttons =
      kNumOfButtons - (has_ipx ? 0 : 1) - (config::kWolapiEnabled ? 0 : 1);
  //------------------------------------------------------------------------
  //	Redraw values: in order from "top" to "bottom" layer of the dialog
  //------------------------------------------------------------------------
  enum class RedrawType {
    REDRAW_NONE = 0,
    REDRAW_BUTTONS = 1,     // includes map interior & coord values
    REDRAW_BACKGROUND = 2,  // includes box, map bord, key, coord labels, btns
    REDRAW_ALL = REDRAW_BACKGROUND
  };
  using enum RedrawType;

  //------------------------------------------------------------------------
  //	Dialog variables:
  //------------------------------------------------------------------------
  GameType retval = GAME_NORMAL;  // return value
  int selection = 0;
  game::TextButton* buttons[kNumOfButtons] = {};

  //------------------------------------------------------------------------
  //	Buttons
  //------------------------------------------------------------------------
  game::GadgetList commands;  // the button list

  //------------------------------------------------------------------------
  // If IPX not active then do only the modem serial dialog
  //------------------------------------------------------------------------
  //	if ( !Ipx.Is_IPX() ) {
  //		return( Select_Serial_Dialog() );
  //	}

  game::TextButton modemserialbtn(kUiSkin, kButtonModemserial, TXT_MODEM_SERIAL,
                                  kButtonFont, kButtonFlags,
                                  base::Point{d_modemserial_x, d_modemserial_y},
                                  d_modemserial_w, d_modemserial_h);

  game::TextButton skirmishbtn(
      kUiSkin, kButtonSkirmish, TXT_SKIRMISH, kButtonFont, kButtonFlags,
      base::Point{d_skirmish_x, d_skirmish_y}, d_skirmish_w, d_skirmish_h);

  game::TextButton ipxbtn(kUiSkin, kButtonIpx, TXT_NETWORK, kButtonFont,
                          kButtonFlags, base::Point{d_ipx_x, d_ipx_y}, d_ipx_w,
                          d_ipx_h);

  //	ajw
  game::TextButton wolbtn(kUiSkin, kButtonWol, TXT_WOL_INTERNETBUTTON,
                          kButtonFont, kButtonFlags,
                          base::Point{d_wol_x, d_wol_y}, d_wol_w, d_wol_h);

  if (!has_ipx) {
    d_cancel_y = d_ipx_y;
    d_dialog_h -= d_cancel_h;
  }

  game::TextButton cancelbtn(kUiSkin, kButtonCancel, TXT_CANCEL, kButtonFont,
                             kButtonFlags, base::Point{d_cancel_x, d_cancel_y},
                             d_cancel_w, d_cancel_h);

  //------------------------------------------------------------------------
  //	Initialize
  //------------------------------------------------------------------------
  PixelView& view = TheScreen().visible_view();
  //------------------------------------------------------------------------
  //	Create the list
  //------------------------------------------------------------------------
  commands.Add(modemserialbtn);
  commands.Add(skirmishbtn);
  if (has_ipx) {
    commands.Add(ipxbtn);
  }
  if constexpr (config::kWolapiEnabled) {
    commands.Add(wolbtn);  //	ajw
  }
  commands.Add(cancelbtn);

  //------------------------------------------------------------------------
  //	Fill array of button ptrs
  //------------------------------------------------------------------------
  int curbutton = 0;
  base::At(buttons, 0) = &modemserialbtn;
  base::At(buttons, 1) = &skirmishbtn;
  int iButton = 2;
  if (has_ipx) {
    base::At(buttons, iButton++) = &ipxbtn;
  }
  if constexpr (config::kWolapiEnabled) {
    base::At(buttons, iButton++) = &wolbtn;  //	ajw
  }
  base::At(buttons, iButton) = &cancelbtn;
  base::At(buttons, curbutton)->TurnOn();

  game::TheKeyboard().Clear();

  //------------------------------------------------------------------------
  //	Main Processing Loop
  //------------------------------------------------------------------------
  RedrawType display = REDRAW_ALL;  // true = re-draw everything
  bool process = true;              // loop while true
  bool pressed = false;
  while (process) {
    //.....................................................................
    //	Invoke game callback
    //.....................................................................
    ServiceRealTime();

    //.....................................................................
    //	Refresh display if needed
    //.....................................................................
    if (display != REDRAW_NONE) {
      game::TheMouse().Hide();
      if (display >= REDRAW_BACKGROUND) {
        //...............................................................
        //	Refresh the backdrop
        //...............................................................
        Load_Title_Page(true);
        ThePalettes().title_palette().Set();

        //...............................................................
        //	Draw the background
        //...............................................................
        Dialog_Box(d_dialog_x, d_dialog_y, d_dialog_w, d_dialog_h);
        Draw_Caption(view, TXT_SELECT_MPLAYER_GAME, d_dialog_x, d_dialog_y,
                     d_dialog_w);
      }

      //..................................................................
      //	Redraw buttons
      //..................................................................
      if (display >= REDRAW_BUTTONS) {
        commands.FlagToRedraw();
      }
      game::TheMouse().Show();
      display = REDRAW_NONE;
    }

    //.....................................................................
    //	Get user input
    //.....................................................................
    const engine::window::KeyNumber input =
        commands.Input(view).key;  // input from user

    //.....................................................................
    //	Process input
    //.....................................................................
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonModemserial):
        selection = kButtonModemserial;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonSkirmish):
        selection = kButtonSkirmish;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonIpx):
        selection = kButtonIpx;
        pressed = true;
        break;

      case engine::window::ButtonKey(kButtonWol):  //	ajw
        selection = kButtonWol;
        pressed = true;
        break;

      case KN_ESC:
      case engine::window::ButtonKey(kButtonCancel):
        selection = kButtonCancel;
        pressed = true;
        break;

      case KN_UP:
        base::At(buttons, curbutton)->TurnOff();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton--;
        if (curbutton < 0) {
          curbutton = num_of_buttons - 1;
        }
        base::At(buttons, curbutton)->TurnOn();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_DOWN:
        base::At(buttons, curbutton)->TurnOff();
        base::At(buttons, curbutton)->FlagToRedraw();
        curbutton++;
        if (curbutton > num_of_buttons - 1) {
          curbutton = 0;
        }
        base::At(buttons, curbutton)->TurnOn();
        base::At(buttons, curbutton)->FlagToRedraw();
        break;

      case KN_RETURN:
        selection = curbutton + kButtonModemserial;
        pressed = true;
        break;

      default:
        break;
    }

    if (pressed) {
      //..................................................................
      // to make sure the selection is correct in case they used the mouse
      //..................................................................
      base::At(buttons, curbutton)->TurnOff();
      base::At(buttons, curbutton)->FlagToRedraw();
      curbutton = selection - kButtonModemserial;
      //	BUTTON_WOL is in the enum either way, but only takes a slot in
      //	buttons[] when it was actually built.
      if (!config::kWolapiEnabled && selection > kButtonWol) {
        curbutton--;
      }
      if (selection == kButtonCancel && !has_ipx) {
        curbutton--;
      }
      DCHECK(base::At(buttons, curbutton) != nullptr);
      base::At(buttons, curbutton)->TurnOn();
      base::At(buttons, curbutton)->ShowPressed();
      base::At(buttons, curbutton)->DrawIfNeeded(view, true);

      switch (selection) {
        case kButtonModemserial:

          //............................................................
          // Pop up the modem/serial/com port dialog
          //............................................................
          retval = Select_Serial_Dialog();

          if (retval != GAME_NORMAL) {
            process = false;
          } else {
            base::At(buttons, curbutton)->ShowRaised();
            display = REDRAW_ALL;
          }
          break;

        case kButtonSkirmish:
          TheSession().Type = GAME_SKIRMISH;
          if (Com_Scenario_Dialog(true)) {
            retval = GAME_SKIRMISH;
            process = false;
            TheSession().IsAftermath = Is_Aftermath_Installed();
            //	ajw I'll bet this was needed before also...
            TheSession().ScenarioIsOfficial =
                TheSession()
                    .Scenarios.at(TheSession().Options.ScenarioIndex)
                    ->Get_Official();
          } else {
            base::At(buttons, curbutton)->ShowRaised();
            TheSession().Type = GAME_NORMAL;
            display = REDRAW_ALL;
          }
          break;

        case kButtonIpx:
          retval = GAME_IPX;
          process = false;
          break;

        case kButtonWol:  //	ajw
          retval = GAME_INTERNET;
          process = false;
          break;

        case kButtonCancel:
          retval = GAME_NORMAL;
          process = false;
          break;
        default:
          break;
      }

      pressed = false;
    }
  }
  return retval;

} /* end of Select_MPlayer_Game */

/***************************************************************************
 * Clear_Listbox -- clears the given list box                              *
 *                                                                         *
 * This routine assumes the items in the given list box are character * buffers;
 *it deletes each item in the list, then clears the list. *
 *                                                                         *
 * INPUT:                                                                  *
 *		list			ptr to listbox
 **
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none.
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *		none.
 **
 *                                                                         *
 * HISTORY:                                                                *
 *   11/29/1995 BRR : Created.                                             *
 *=========================================================================*/
void Clear_Listbox(game::ListBox* list) {
  list->Clear();
}  // end of Clear_Listbox

/***************************************************************************
 * Computer_Message -- "sends" a message from the computer                 *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   06/06/1995 BRR : Created.                                             *
 *=========================================================================*/
void Computer_Message() {
} /* end of Computer_Message */

/***************************************************************************
 * Surrender_Dialog -- Prompts user for surrendering                       *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = user cancels, 1 = user wants to surrender.                     *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   07/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int Surrender_Dialog(int text) { return Surrender_Dialog(TextString(text)); }

int Surrender_Dialog(const char* text) {
  //------------------------------------------------------------------------
  //	Dialog & button dimensions
  //------------------------------------------------------------------------
  constexpr int kDDialogW = 480;                           // dialog width
  constexpr int kDDialogH = 126;                           // dialog height
  constexpr int kDDialogX = (640 - kDDialogW) / 2;         // centered x-coord
  constexpr int kDDialogY = (400 - kDDialogH) / 2;         // centered y-coord
  constexpr int kDDialogCx = kDDialogX + (kDDialogW / 2);  // coord of x-center
  constexpr int kDMargin = 10;                    // margin width/height
  constexpr int kDTopmargin = 40;                 // top margin
  constexpr int kDOkW = 90;                       // OK width
  constexpr int kDOkH = 18;                       // OK height
  constexpr int kDOkX = kDDialogCx - kDOkW - 10;  // OK x
  constexpr int kDOkY = kDDialogY + kDDialogH - kDOkH - (kDMargin * 2);  // OK y
  constexpr int kDCancelW = 90;               // Cancel width
  constexpr int kDCancelH = 18;               // Cancel height
  constexpr int kDCancelX = kDDialogCx + 10;  // Cancel x
  constexpr int kDCancelY =
      kDDialogY + kDDialogH - kDCancelH - (kDMargin * 2);  // Cancel y

  //------------------------------------------------------------------------
  //	Button enumerations
  //------------------------------------------------------------------------
  constexpr int kButtonOk = 100;
  constexpr int kButtonCancel = 101;

  //------------------------------------------------------------------------
  //	Buttons
  //------------------------------------------------------------------------
  game::GadgetList commands;  // the button list

  game::TextButton okbtn(kUiSkin, kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
                         base::Point{kDOkX, kDOkY}, kDOkW, kDOkH);

  game::TextButton cancelbtn(kUiSkin, kButtonCancel, TXT_CANCEL, kButtonFont,
                             kButtonFlags, base::Point{kDCancelX, kDCancelY},
                             kDCancelW, kDCancelH);

  game::TextButton* buttons[2];
  int curbutton = 0;

  //------------------------------------------------------------------------
  //	Initialize
  //------------------------------------------------------------------------
  PixelView& view = TheScreen().visible_view();

  //------------------------------------------------------------------------
  //	Create the button list
  //------------------------------------------------------------------------
  commands.Add(okbtn);
  commands.Add(cancelbtn);

  base::At(buttons, 0) = &okbtn;
  base::At(buttons, 1) = &cancelbtn;
  base::At(buttons, curbutton)->TurnOn();

  //------------------------------------------------------------------------
  //	Main Processing Loop
  //------------------------------------------------------------------------
  int retcode = 0;
  bool display = true;
  bool process = true;
  while (process) {
    //.....................................................................
    //	Invoke game callback
    //.....................................................................
    if ((TheSession().Type != GAME_SKIRMISH) && RunFrame()) {
      retcode = 0;
      process = false;
    }

    //.....................................................................
    //	Refresh display if needed
    //.....................................................................
    if (display) {
      display = false;

      //..................................................................
      //	Display the dialog box
      //..................................................................
      game::TheMouse().Hide();
      Dialog_Box(kDDialogX, kDDialogY, kDDialogW, kDDialogH);
      Draw_Caption(view, TXT_NONE, kDDialogX, kDDialogY, kDDialogW);

      //...............................................................
      //	Draw the captions
      //...............................................................
      // Stalemate games.
      TextPrinter(view, {Get_Color_Scheme(), game::kTransparentBlack, kTextFont,
                         TPF_CENTER | kTextFlags})
          .Print(text, {kDDialogCx, kDDialogY + kDTopmargin});

      //..................................................................
      //	Redraw the buttons
      //..................................................................
      commands.FlagToRedraw();
      game::TheMouse().Show();
    }

    //.....................................................................
    //	Get user input
    //.....................................................................
    const engine::window::KeyNumber input = commands.Input(view).key;

    //.....................................................................
    //	Process input
    //.....................................................................
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonOk):
        retcode = 1;
        process = false;
        break;

      case engine::window::ButtonKey(kButtonCancel):
        retcode = 0;
        process = false;
        break;

      case KN_RETURN:
        if (curbutton == 0) {
          retcode = 1;
        } else {
          retcode = 0;
        }
        process = false;
        break;

      case KN_ESC:
        retcode = 0;
        process = false;
        break;

      case KN_RIGHT:
        base::At(buttons, curbutton)->TurnOff();
        curbutton++;
        if (curbutton > 1) {
          curbutton = 0;
        }
        base::At(buttons, curbutton)->TurnOn();
        break;

      case KN_LEFT:
        base::At(buttons, curbutton)->TurnOff();
        curbutton--;
        if (curbutton < 0) {
          curbutton = 1;
        }
        base::At(buttons, curbutton)->TurnOn();
        break;

      default:
        break;
    }
  }

  //------------------------------------------------------------------------
  //	Redraw the display
  //------------------------------------------------------------------------
  TheScreen().hidden_view().Clear();
  TheMap().Flag_To_Redraw(true);
  TheMap().Render();

  return retcode;
}

/***************************************************************************
 * Abort_Dialog -- Prompts user for confirmation on aborting the mission
 **
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      1 = user confirms abort, 0 = user cancels
 **
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   07/05/1995 BRR : Created.                                             *
 *=========================================================================*/
int Abort_Dialog() {
  //------------------------------------------------------------------------
  //	Dialog & button dimensions
  //------------------------------------------------------------------------
  constexpr int kDDialogW = 340;                           // dialog width
  constexpr int kDDialogH = 126;                           // dialog height
  constexpr int kDDialogX = (640 - kDDialogW) / 2;         // centered x-coord
  constexpr int kDDialogY = (400 - kDDialogH) / 2;         // centered y-coord
  constexpr int kDDialogCx = kDDialogX + (kDDialogW / 2);  // coord of x-center
  constexpr int kDMargin = 10;                      // margin width/height
  constexpr int kDTopmargin = 40;                   // top margin
  constexpr int kDYesW = 90;                        // YES width
  constexpr int kDYesH = 18;                        // YES height
  constexpr int kDYesX = kDDialogCx - kDYesW - 10;  // YES x
  constexpr int kDYesY =
      kDDialogY + kDDialogH - kDYesH - (kDMargin * 2);  // YES y
  constexpr int kDNoW = 90;                             // Cancel width
  constexpr int kDNoH = 18;                             // Cancel height
  constexpr int kDNoX = kDDialogCx + 10;                // Cancel x
  constexpr int kDNoY =
      kDDialogY + kDDialogH - kDNoH - (kDMargin * 2);  // Cancel y

  //------------------------------------------------------------------------
  //	Button enumerations
  //------------------------------------------------------------------------
  constexpr int kButtonYes = 100;
  constexpr int kButtonNo = 101;

  //------------------------------------------------------------------------
  //	Buttons
  //------------------------------------------------------------------------
  game::GadgetList commands;  // the button list

  game::TextButton yesbtn(kUiSkin, kButtonYes, TXT_YES, kButtonFont,
                          kButtonFlags, base::Point{kDYesX, kDYesY}, kDYesW,
                          kDYesH);

  game::TextButton nobtn(kUiSkin, kButtonNo, TXT_NO, kButtonFont, kButtonFlags,
                         base::Point{kDNoX, kDNoY}, kDNoW, kDNoH);

  game::TextButton* buttons[2];
  int curbutton = 0;

  //------------------------------------------------------------------------
  //	Initialize
  //------------------------------------------------------------------------
  PixelView& view = TheScreen().visible_view();

  //------------------------------------------------------------------------
  //	Create the button list
  //------------------------------------------------------------------------
  commands.Add(yesbtn);
  commands.Add(nobtn);

  base::At(buttons, 0) = &yesbtn;
  base::At(buttons, 1) = &nobtn;
  base::At(buttons, curbutton)->TurnOn();

  //------------------------------------------------------------------------
  //	Main Processing Loop
  //------------------------------------------------------------------------
  int retcode = 0;
  bool display = true;
  bool process = true;
  while (process) {
    //.....................................................................
    //	Invoke game callback
    //.....................................................................
    if ((TheSession().Type != GAME_SKIRMISH) && RunFrame()) {
      retcode = 0;
      process = false;
    }

    //.....................................................................
    //	Refresh display if needed
    //.....................................................................
    if (display) {
      display = false;

      //..................................................................
      //	Display the dialog box
      //..................................................................
      game::TheMouse().Hide();
      Dialog_Box(kDDialogX, kDDialogY, kDDialogW, kDDialogH);
      Draw_Caption(view, TXT_NONE, kDDialogX, kDDialogY, kDDialogW);

      //...............................................................
      //	Draw the captions
      //...............................................................
      TextPrinter(view, {Get_Color_Scheme(), game::kTransparentBlack, kTextFont,
                         TPF_CENTER | kTextFlags})
          .Print(TextString(TXT_CONFIRM_EXIT),
                 {kDDialogCx, kDDialogY + kDTopmargin});

      //..................................................................
      //	Redraw the buttons
      //..................................................................
      commands.FlagToRedraw();
      game::TheMouse().Show();
    }

    //.....................................................................
    //	Get user input
    //.....................................................................
    const engine::window::KeyNumber input = commands.Input(view).key;

    //.....................................................................
    //	Process input
    //.....................................................................
    switch (static_cast<int>(input)) {
      case engine::window::ButtonKey(kButtonYes):
        retcode = 1;
        process = false;
        break;

      case engine::window::ButtonKey(kButtonNo):
        retcode = 0;
        process = false;
        break;

      case KN_RETURN:
        if (curbutton == 0) {
          retcode = 1;
        } else {
          retcode = 0;
        }
        process = false;
        break;

      case KN_ESC:
        retcode = 0;
        process = false;
        break;

      case KN_RIGHT:
        base::At(buttons, curbutton)->TurnOff();
        curbutton++;
        if (curbutton > 1) {
          curbutton = 0;
        }
        base::At(buttons, curbutton)->TurnOn();
        break;

      case KN_LEFT:
        base::At(buttons, curbutton)->TurnOff();
        curbutton--;
        if (curbutton < 0) {
          curbutton = 1;
        }
        base::At(buttons, curbutton)->TurnOn();
        break;

      default:
        break;
    }
  }

  //------------------------------------------------------------------------
  //	Redraw the display
  //------------------------------------------------------------------------
  TheScreen().hidden_view().Clear();
  TheMap().Flag_To_Redraw(true);
  TheMap().Render();

  return retcode;
}

/************************** end of mplayer.cpp *****************************/

}  // namespace ra
