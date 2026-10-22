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

/* $Header: /CounterStrike/MSGBOX.CPP 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : OPTIONS.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : June 8, 1994 *
 *                                                                                             *
 *                  Last Update : August 24, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * WWMessageBox::Process -- Handles all the options graphic
 *interface.                       *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/ui/msgbox.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "ra/assets/screen.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/startup/conquer.h"
#include "ra/startup/game_state.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"
#include "ra/ui/ui_skin.h"

namespace ra {

using enum engine::window::KeyNumber;

/***********************************************************************************************
 * WWMessageBox::Process -- pops up a message with yes/no, etc *
 *                                                                                             *
 * This function displays a dialog box with a one-line message, and * up to two
 *buttons. The 2nd button is optional. The buttons default * to "OK" and
 *nothing, respectively. The hotkeys for the buttons are * RETURN and ESCAPE. *
 *                                                                                             *
 * INPUT: * msg         message to display * b1txt         text for 1st button *
 *      b2txt         text for 2nd button; NULL = no 2nd button *
 *                                                                                             *
 * OUTPUT: * # of button selected (0 = 1st) *
 *                                                                                             *
 * WARNINGS: * 'msg' text must be <= 38 chars * 'b1txt' and 'b2txt' must each be
 *<= 18 chars                                           *
 *                                                                                             *
 * HISTORY: * 11/08/1994 BR : Created. * 05/18/1995 JLB : Uses new font and
 *dialog style.                                          * 08/24/1995 JLB :
 *Handles three buttons.                                                   *
 *=============================================================================================*/
#define BUTTON_1 1
#define BUTTON_2 2
#define BUTTON_3 3
#define BUTTON_FLAG 0x8000
int WWMessageBox::Process(const char* msg, const char* b1txt, const char* b2txt,
                          const char* b3txt, bool preserve) const {
#define BUFFSIZE (511)
  char buffer[BUFFSIZE];
  int retval = -1;
  int selection = 0;
  game::TextButton* buttons[3] = {};
  std::vector<uint8_t> back;
  bool display = true;  // display level
  int realval[5] = {};

  // A missing or empty button text means no such button.
  const std::string_view button1_text = b1txt != nullptr ? b1txt : "";
  const std::string_view button2_text = b2txt != nullptr ? b2txt : "";
  const std::string_view button3_text = b3txt != nullptr ? b3txt : "";

  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(kTextFont, kTextFlags);

  /*
  **	Examine the optional button parameters. Fetch the width and starting
  **	characters for each.
  */
  int bwidth = 0;
  int bheight = 0;  // button width and height
  int numbuttons = 0;
  if (!button1_text.empty()) {
    /*
    **	Build the button list.
    */
    bheight = FontLineHeight(font) + 4;
    bwidth = std::max(StringPixelWidth(font, button1_text) + 16, 30 * 2);

    if (!button2_text.empty()) {
      numbuttons = 2;
      bwidth = std::max(StringPixelWidth(font, button2_text) + 16, bwidth);

      if (!button3_text.empty()) {
        numbuttons = 3;
      }

    } else {
      numbuttons = 1;
    }
  }

  /*
  **	Determine the dimensions of the text to be used for the dialog box.
  **	These dimensions will control how the dialog box looks.
  */
  buffer[BUFFSIZE - 1] = 0;
  base::SafeCopy(buffer, msg);
  int width = 0;
  int height = 0;
  const int lines = Format_Window_String(font, buffer, 510, width, height);
  TextPrintType tpf = kTextFlags;

  width = std::max(width, 180);
  width += 80;
  height += numbuttons == 0 ? 80 : 120;

  // make sure dialog is wide enough for the buttons
  width = std::max((bwidth * numbuttons) + 80, width);

  const int x = (TheScreen().visible_view().width() - width) / 2;
  const int y = (TheScreen().visible_view().height() - height) / 2;
  int printx = x + 40;

  /*
  **	Special hack to center a one line dialog box text.
  */
  if (lines == 1) {
    printx = x + (width / 2);
    tpf = tpf | TPF_CENTER;
  }

  /*
  **	Initialize the button structures. All are initialized, even though one
  *(or none) may *	actually be added to the button list.
  */
  // DOS BUILD GERMAN BUTTONS NEED TO ONE ON TOP OF THE OTHER  VG 11/6/96
  game::TextButton button1(
      kUiSkin, BUTTON_1, button1_text, kButtonFont, kButtonFlags,
      base::Point{x + (numbuttons == 1 ? (width - bwidth) / 2 : 40),
                  y + height - (bheight + 30)},
      bwidth);

  /*
  **	Center button.
  */
  game::TextButton button2(
      kUiSkin, BUTTON_2, button2_text, kButtonFont, kButtonFlags,
      base::Point{x + width - (bwidth + 40), y + height - (bheight + 30)},
      bwidth);

  /*
  **	Right button.
  */
  game::TextButton button3(kUiSkin, BUTTON_3, button3_text, kButtonFont,
                           kButtonFlags,
                           base::Point{0, y + height - (bheight + 30)});
  button3.SetPosition(
      base::Point{x + ((width - button3.width()) / 2), button3.y()});

  game::GadgetList buttonlist;
  int curbutton = 0;

  /*
  **	Add and initialize the buttons to the button list.
  */
  if (numbuttons > 0) {
    buttonlist.Add(button1);
    buttons[0] = &button1;
    realval[0] = BUTTON_1;
    if (numbuttons > 2) {
      buttons[1] = &button3;
      realval[1] = BUTTON_3;
      buttonlist.Add(button2);
      buttonlist.Add(button3);
      buttons[2] = &button2;
      realval[2] = BUTTON_2;
      base::At(buttons, curbutton)->TurnOn();
    } else {
      if (numbuttons == 2) {
        buttonlist.Add(button2);
        buttons[1] = &button2;
        realval[1] = BUTTON_2;
        base::At(buttons, curbutton)->TurnOn();
      }
    }
  }

  /*
  **	Draw the dialog.
  */
  game::TheMouse().Hide();
  if (preserve) {
    back.resize(base::ToSize(width * height));
    TheScreen().visible_view().CopyToBuffer(base::Rect{x, y, width, height},
                                            back);
  }
  Dialog_Box(x, y, width, height);
  Draw_Caption(view, Caption, x, y, width);

  /*
  **	Draw the body of the message.
  */
  const TextPrinter body(
      view, {Get_Color_Scheme(), game::kTransparentBlack, kTextFont, tpf});
  body.Print(buffer, {printx, y + 40});

  /*
  **	Redraw the buttons.
  */
  if (!buttonlist.empty()) {
    buttonlist.DrawAll(view);
  }
  game::TheMouse().Show();

  /*
  **	Main Processing Loop.
  */
  if (!buttonlist.empty()) {
    bool process = true;  // loop while true
    bool pressed = false;
    while (process) {

      if (display) {
        display = false;

        game::TheMouse().Hide();
        Dialog_Box(x, y, width, height);
        Draw_Caption(view, Caption, x, y, width);

        /*
        **	Draw the body of the message.
        */
        body.Print(buffer, {printx, y + 40});

        /*
        **	Redraw the buttons.
        */
        if (!buttonlist.empty()) {
          buttonlist.DrawAll(view);
        }
        game::TheMouse().Show();
      }

      /*
      **	Invoke game callback.
      */
      ServiceRealTime();

      /*
      **	Fetch and process input.
      */
      engine::window::KeyNumber input = buttonlist.Input(view).key;
      //	I really hate to do this, but...      ajw
      if (TheGameState().cancel_msgbox()) {
        TheGameState().cancel_msgbox() = false;
        input = KN_ESC;
      }
      switch (static_cast<int>(input)) {
        case KN_ESC:
          selection = base::At(realval, numbuttons - 1);
          pressed = true;

          break;

        case BUTTON_1 | BUTTON_FLAG:
          selection = realval[0];
          pressed = true;
          break;

        case BUTTON_2 | BUTTON_FLAG:
          if (numbuttons > 2) {
            selection = realval[2];
          } else {
            selection = realval[1];
          }
          pressed = true;
          break;

        case BUTTON_3 | BUTTON_FLAG:
          selection = realval[1];
          pressed = true;
          break;

        case KN_LEFT:
          if (numbuttons > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton--;
            if (curbutton < 0) {
              curbutton = numbuttons - 1;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (numbuttons > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton++;
            if (curbutton > numbuttons - 1) {
              curbutton = 0;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        case KN_RETURN:
          selection = base::At(realval, curbutton);
          pressed = true;
          break;

        /*
        **	Check 'input' to see if it's the 1st char of button text
        */
        default:
          break;
      }

      if (pressed) {
        /*
        **	Turn all the buttons off.
        */
        auto* toggle =
            dynamic_cast<game::TextButton*>(buttonlist.Extract(BUTTON_1));
        if (toggle != nullptr) {
          toggle->TurnOff();
          toggle->ShowRaised();
        }
        toggle = dynamic_cast<game::TextButton*>(buttonlist.Extract(BUTTON_2));
        if (toggle != nullptr) {
          toggle->TurnOff();
          toggle->ShowRaised();
        }
        toggle = dynamic_cast<game::TextButton*>(buttonlist.Extract(BUTTON_3));
        if (toggle != nullptr) {
          toggle->TurnOff();
          toggle->ShowRaised();
        }

        /*
        **	Turn on and depress the button that was selected.
        */
        if (selection == BUTTON_1 || selection == BUTTON_2 ||
            selection == BUTTON_3) {
          auto* button =
              dynamic_cast<game::TextButton*>(buttonlist.Extract(selection));
          if (button != nullptr) {
            button->TurnOn();
            button->ShowPressed();
          }
        }
        game::TheMouse().Hide();
        buttonlist.DrawAll(view, true);
        game::TheMouse().Show();

        switch (selection) {
          case BUTTON_1:
            retval = 0;
            process = false;
            break;

          case BUTTON_2:
            retval = 1;
            process = false;
            break;

          case BUTTON_3:
            retval = 2;
            process = false;
            break;
          default:
            break;
        }

        pressed = false;
      }
    }

  } else {
    game::TheKeyboard().Clear();
  }

  /*
  **	Restore the screen if necessary.
  */
  if (preserve) {
    game::TheMouse().Hide();
    TheScreen().visible_view().CopyFromBuffer(base::Rect{x, y, width, height},
                                              back);

    back.clear();

    game::TheMouse().Show();
  }
  return retval;
}

/***********************************************************************************************
 * WWMessageBox::Process -- this one takes integer text arguments *
 *                                                                                             *
 * INPUT: * msg         message to display * b1txt         text for 1st button *
 *      b2txt         text for 2nd button; NULL = no 2nd button *
 *                                                                                             *
 * OUTPUT: * # of button selected (0 = 1st) *
 *                                                                                             *
 * WARNINGS: * 'msg' text must be <= 38 chars * 'b1txt' and 'b2txt' must each be
 *<= 18 chars                                           *
 *                                                                                             *
 * HISTORY: * 12/12/1994 BR : Created. * 06/18/1995 JLB : Simplified. *
 *=============================================================================================*/
int WWMessageBox::Process(int msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(TextString(msg), b1txt, b2txt, b3txt, preserve);
}

/***********************************************************************************************
 * WWMessageBox::Process -- Displays message box. *
 *                                                                                             *
 *    This routine will display a message box and wait for player input. It
 *varies from the    * other message box functions only in the type of
 *parameters it takes.                     *
 *                                                                                             *
 * INPUT:   msg   -- Pointer to text string for the message itself. *
 *                                                                                             *
 *          b1txt -- Text number for the "ok" button. *
 *                                                                                             *
 *          b2txt -- Text number for the "cancel" button. *
 *                                                                                             *
 * OUTPUT:  Returns with the button selected. "true" if "OK" was pressed, and
 *"false" if       * "CANCEL" was pressed. *
 *                                                                                             *
 * WARNINGS:   none *
 *                                                                                             *
 * HISTORY: * 06/18/1995 JLB : Created. *
 *=============================================================================================*/
int WWMessageBox::Process(const char* msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(msg, TextString(b1txt), TextString(b2txt), TextString(b3txt),
                 preserve);
}

}  // namespace ra
