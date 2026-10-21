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

/* $Header:   F:\projects\c&c\vcs\code\msgbox.cpv   2.18   16 Oct 1995 16:50:48
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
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
 * Functions: * CCMessageBox::Process -- Handles all the options graphic
 *interface.                         * CCMessageBox::Process -- Displays message
 *box.                                              *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "td/ui/msgbox.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/data/text.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"
#include "td/ui/textbtn.h"

namespace td {

using enum engine::window::KeyNumber;

#ifdef JAPANESE
CCMessageBox::CCMessageBox(int caption, bool pict)
    : Caption(caption), IsPicture(pict) {}
#endif

/***********************************************************************************************
 * CCMessageBox::Process -- pops up a message with yes/no, etc *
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
int CCMessageBox::Process(const char* msg, const char* b1txt, const char* b2txt,
                          const char* b3txt, bool preserve) const {
#define BUFFSIZE (511)
  // #define BUFFSIZE (255)
  char buffer[BUFFSIZE];
  int retval = -1;   // The pressed button's index: 0, 1 or 2.
  bool process = false;        // loop while true
  engine::window::KeyNumber input = KN_NONE;  // user input
  int selection = 0;
  bool pressed = false;
  int curbutton = 0;
  TextButtonClass* buttons[3];
  std::vector<uint8_t> back;
  bool display = false;  // display level
  int realval[5];

  const int factor = TheScreen().visible_view().width() == 320 ? 1 : 2;

  if (b1txt && *b1txt == '\0') {
    b1txt = nullptr;
  }
  if (b2txt && *b2txt == '\0') {
    b2txt = nullptr;
  }
  if (b3txt && *b3txt == '\0') {
    b3txt = nullptr;
  }

  PixelView& view = TheScreen().visible_view();

  /*
  **	Examine the optional button parameters. Fetch the width and starting
  **	characters for each.
  */
  const FontStyle font = TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW);
  int bwidth = 0;   // button width
  int bheight = 0;  // button height
  int numbuttons = 0;
  if (b1txt) {
    /*
    **	Build the button list.
    */
    bheight = FontLineHeight(font) + (2 * factor);
    bwidth = std::max<int>(StringPixelWidth(font, b1txt) + (8 * factor),
                           30 * factor);

    if (b2txt) {
      numbuttons = 2;
      bwidth =
          std::max<int>(StringPixelWidth(font, b2txt) + (8 * factor), bwidth);

      if (b3txt) {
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
  base::At(buffer, BUFFSIZE - 1) = 0;
  base::SafeCopy(std::span(buffer).first(BUFFSIZE - 1), msg);
  int width = 0;
  int height = 0;

  Format_Window_String(font, buffer, 255 * factor, width, height);

  // BG #ifdef JAPANESE
  // BG 	if(!IsPicture) {
  // BG #else
  width = std::max(width, 50 * factor);
  width += 40 * factor;
  // BG #endif
  // BG #ifdef JAPANESE
  // BG 	}
  // BG #endif
  height += numbuttons == 0 ? 30 * factor : 60 * factor;

  const int x = (TheScreen().visible_view().width() - width) / 2;
  const int y = (TheScreen().visible_view().height() - height) / 2;

  /*
  **	Initialize the button structures. All are initialized, even though one
  *(or none) may *	actually be added to the button list.
  */
  TextButtonClass button1(
      BUTTON_1, b1txt != nullptr ? b1txt : "", FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{x + (numbuttons == 1 ? (width - bwidth) / 2 : 10 * factor),
                  y + height - (bheight + (5 * factor))},
      bwidth);

  TextButtonClass button2(BUTTON_2, b2txt != nullptr ? b2txt : "",
                          FontType::k6PointGradient,
                          TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                          base::Point{x + width - (bwidth + (10 * factor)),
                                      y + height - (bheight + (5 * factor))},
                          bwidth);

  TextButtonClass button3(
      BUTTON_3, b3txt != nullptr ? b3txt : "", FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{0, y + height - (bheight + (5 * factor))});
  button3.SetPosition(
      base::Point{x + ((width - button3.width()) / 2), button3.y()});

  game::GadgetList buttonlist;
  curbutton = 0;

  /*
  **	Add and inialize the buttons to the button list.
  */
  if (numbuttons) {
    buttonlist.Add(button1);
    base::At(buttons, 0) = &button1;
    base::At(realval, 0) = BUTTON_1;
    if (numbuttons > 2) {
      base::At(buttons, 1) = &button3;
      base::At(realval, 1) = BUTTON_3;
      buttonlist.Add(button2);
      buttonlist.Add(button3);
      base::At(buttons, 2) = &button2;
      base::At(realval, 2) = BUTTON_2;
      base::At(buttons, curbutton)->TurnOn();
    } else if (numbuttons == 2) {
      buttonlist.Add(button2);
      base::At(buttons, 1) = &button2;
      base::At(realval, 1) = BUTTON_2;
      base::At(buttons, curbutton)->TurnOn();
    }
  }

  /*
  **	Draw the dialog.
  */
  const TextPrinter message(
      view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
             TPF_USE_GRAD_PAL | TPF_NOSHADOW});
  game::TheMouse().Hide();
  if (preserve) {
    back.resize(base::ToSize(width * height));
    TheScreen().visible_view().CopyToBuffer(base::Rect{x, y, width, height},
                                            std::span(back));
  }
  // display = true;
#ifdef JAPANESE
  if (IsPicture) {
    if (const auto file = OpenGameFile(msg)) {
      CopyPictureToPage(engine::gfx::ReadCpsImage(*file),
                        TheScreen().sys_mem_page());
    }
    PixelView& picture = TheScreen().sys_mem_page().view();
    picture.BlitTo(TheScreen().visible_view(),
                   base::Rect{0, 0, picture.width(), picture.height()}, 160,
                   100);
  } else {
#endif
    Dialog_Box(view, x, y, width, height);
    Draw_Caption(view, Caption, x, y, width);

    /*
    **	Draw the caption.
    */
    message.Print(buffer, {x + (20 * factor), y + (25 * factor)});
#ifdef JAPANESE
  }
#endif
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
    process = true;
    pressed = false;
    while (process) {

      if (display) {
        display = false;

        game::TheMouse().Hide();

#ifdef JAPANESE
        if (IsPicture) {
          if (const auto file = OpenGameFile(msg)) {
            CopyPictureToPage(engine::gfx::ReadCpsImage(*file),
                              TheScreen().sys_mem_page());
          }
          PixelView& picture = TheScreen().sys_mem_page().view();
          picture.BlitTo(TheScreen().visible_view(),
                         base::Rect{0, 0, picture.width(), picture.height()},
                         160, 100);
        } else {
#endif
          Dialog_Box(view, x, y, width, height);
          Draw_Caption(view, Caption, x, y, width);

          /*
          **	Draw the caption.
          */
          message.Print(buffer, {x + (20 * factor), y + (25 * factor)});
#ifdef JAPANESE
        }
#endif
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
      Call_Back();

      /*
      **	Fetch and process input.
      */
      input = buttonlist.Input(view).key;
      switch (static_cast<int>(input)) {
        case BUTTON_1 | BUTTON_FLAG:
          selection = base::At(realval, 0);
          pressed = true;
          break;

        case KN_ESC:
          if (numbuttons > 2) {
            selection = base::At(realval, 1);
            pressed = true;
          } else {
            selection = base::At(realval, 2);
            pressed = true;
          }
          break;

        case BUTTON_2 | BUTTON_FLAG:
          selection = base::At(realval, 1);
          pressed = true;
          break;

        case BUTTON_3 | BUTTON_FLAG:
          selection = base::At(realval, 2);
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
          selection = curbutton + BUTTON_1;
          pressed = true;
          break;

        /*
        **	Check 'input' to see if it's the 1st char of button text
        */
        default:
#ifdef NEVER
          if (b1char == toupper(engine::window::KeyBuffer::ToAscii(
                            (engine::window::KeyNumber)(input & 0xFF)))) {
            selection = BUTTON_1;
            pressed = true;
          } else if (b2txt != NULL &&
                     b2char == toupper(engine::window::KeyBuffer::ToAscii((
                                   engine::window::KeyNumber)(input & 0xFF)))) {
            selection = BUTTON_2;
            pressed = true;
          }
#endif
          break;
      }

      if (pressed) {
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
    /*
    **	Delay for a brief moment so that the dialog box will be visible long
    **	enough to read the text.
    */
    const engine::platform::Countdown<engine::platform::SystemTickSource> timer{
        int64_t{kTicksPerSecond} * 4};
    while (timer.HasTimeLeft()) {
      Call_Back();
    }
    game::TheKeyboard().Clear();
  }

  /*
  **	Restore the screen if necessary.
  */
  if (preserve) {
    game::TheMouse().Hide();
    TheScreen().visible_view().CopyFromBuffer(base::Rect{x, y, width, height},
                                              std::span(back));
    back.clear();
    game::TheMouse().Show();
  }
  return retval;
}

/***********************************************************************************************
 * CCMessageBox::Process -- this one takes integer text arguments *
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
int CCMessageBox::Process(int msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(Text_String(msg), b1txt, b2txt, b3txt, preserve);
}

/***********************************************************************************************
 * CCMessageBox::Process -- Displays message box. *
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
int CCMessageBox::Process(const char* msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(msg, Text_String(b1txt), Text_String(b2txt),
                 Text_String(b3txt), preserve);
}

}  // namespace td
