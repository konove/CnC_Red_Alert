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

// The message box: its layout, drawing and input loop.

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

// Gadget ids of the three buttons. The button list reports a click on one as
// its id with BUTTON_FLAG set, in place of a key.
#define BUTTON_1 1
#define BUTTON_2 2
#define BUTTON_3 3
#define BUTTON_FLAG 0x8000
int WWMessageBox::Process(const char* msg, const char* b1txt, const char* b2txt,
                          const char* b3txt, bool preserve) const {
// Room for the longest message the box shows, with its terminator.
#define BUFFSIZE (511)
  char buffer[BUFFSIZE];
  int retval = -1;
  int selection = 0;
  // The buttons in screen order, left to right, for Left and Right to step
  // through; realval holds each one's id.
  game::TextButton* buttons[3] = {};
  std::vector<uint8_t> back;
  bool display = true;  // The box needs drawing on the next pass of the loop.
  int realval[5] = {};

  // A missing or empty button text means no such button.
  const std::string_view button1_text = b1txt != nullptr ? b1txt : "";
  const std::string_view button2_text = b2txt != nullptr ? b2txt : "";
  const std::string_view button3_text = b3txt != nullptr ? b3txt : "";

  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(kTextFont, kTextFlags);

  // Count the buttons and size them. The first two share one width, wide
  // enough for either label and never under 60 pixels; the third sizes itself
  // to its own label.
  int bwidth = 0;
  int bheight = 0;
  int numbuttons = 0;
  if (!button1_text.empty()) {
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

  // The wrapped message decides the size of the box: 40 pixels of margin on
  // each side, 40 above it for the caption, and 40 below (80 with buttons, for
  // the button row). The copy is what gets wrapped, since wrapping writes the
  // line breaks into the text.
  buffer[BUFFSIZE - 1] = 0;
  base::SafeCopy(buffer, msg);
  int width = 0;
  int height = 0;
  const int lines = Format_Window_String(font, buffer, 510, width, height);
  TextPrintType tpf = kTextFlags;

  width = std::max(width, 180);
  width += 80;
  height += numbuttons == 0 ? 80 : 120;

  // Make sure the box is wide enough for the buttons side by side.
  width = std::max((bwidth * numbuttons) + 80, width);

  const int x = (TheScreen().visible_view().width() - width) / 2;
  const int y = (TheScreen().visible_view().height() - height) / 2;
  int printx = x + 40;

  // A message of one line is centred in the box; longer ones are set flush
  // left, since centring would centre each line on its own.
  if (lines == 1) {
    printx = x + (width / 2);
    tpf = tpf | TPF_CENTER;
  }

  // All three buttons are built, although only those with a label go into the
  // button list. They sit 30 pixels above the bottom edge.
  // DOS BUILD GERMAN BUTTONS NEED TO ONE ON TOP OF THE OTHER  VG 11/6/96
  game::TextButton button1(
      kUiSkin, BUTTON_1, button1_text, kButtonFont, kButtonFlags,
      base::Point{x + (numbuttons == 1 ? (width - bwidth) / 2 : 40),
                  y + height - (bheight + 30)},
      bwidth);

  // Right button.
  game::TextButton button2(
      kUiSkin, BUTTON_2, button2_text, kButtonFont, kButtonFlags,
      base::Point{x + width - (bwidth + 40), y + height - (bheight + 30)},
      bwidth);

  // Centre button, centred on its own width once that is known.
  game::TextButton button3(kUiSkin, BUTTON_3, button3_text, kButtonFont,
                           kButtonFlags,
                           base::Point{0, y + height - (bheight + 30)});
  button3.SetPosition(
      base::Point{x + ((width - button3.width()) / 2), button3.y()});

  game::GadgetList buttonlist;
  int curbutton = 0;

  // Add the buttons that have labels and highlight the first. A lone button is
  // not highlighted, though Enter still picks it.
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

  // Draw the box, after saving what it covers when the caller asked for that.
  game::TheMouse().Hide();
  if (preserve) {
    back.resize(base::ToSize(width * height));
    TheScreen().visible_view().CopyToBuffer(base::Rect{x, y, width, height},
                                            back);
  }
  Dialog_Box(x, y, width, height);
  Draw_Caption(view, Caption, x, y, width);

  // Draw the body of the message.
  const TextPrinter body(
      view, {Get_Color_Scheme(), game::kTransparentBlack, kTextFont, tpf});
  body.Print(buffer, {printx, y + 40});

  // Draw the buttons.
  if (!buttonlist.empty()) {
    buttonlist.DrawAll(view);
  }
  game::TheMouse().Show();

  // Wait for a button. A box without buttons returns at once, dropping any
  // keys pressed before it went up.
  if (!buttonlist.empty()) {
    bool process = true;  // loop while true
    bool pressed = false;
    while (process) {
      // Redraws the whole box, which has just been drawn above, once on the
      // first pass; nothing sets `display` again.
      if (display) {
        display = false;

        game::TheMouse().Hide();
        Dialog_Box(x, y, width, height);
        Draw_Caption(view, Caption, x, y, width);

        // Draw the body of the message.
        body.Print(buffer, {printx, y + 40});

        // Redraw the buttons.
        if (!buttonlist.empty()) {
          buttonlist.DrawAll(view);
        }
        game::TheMouse().Show();
      }

      // Keep sound, the network and the screen alive while the box waits; this
      // is also where WOL may set the cancel flag checked below.
      ServiceRealTime();

      // Fetch and process input.
      engine::window::KeyNumber input = buttonlist.Input(view).key;
      // A cancel requested from outside the loop (see the class comment) is
      // taken as Esc.
      //	I really hate to do this, but...      ajw
      if (TheGameState().cancel_msgbox()) {
        TheGameState().cancel_msgbox() = false;
        input = KN_ESC;
      }
      switch (static_cast<int>(input)) {
        // Esc picks the rightmost button: realval's last entry.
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

        // Other keys do nothing. The original planned to pick a button by the
        // first letter of its label here, but never did.
        default:
          break;
      }

      if (pressed) {
        // Show the pick: every button raised and unhighlighted, then the
        // picked one pressed and highlighted, all drawn at once.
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

        // Translate the picked button's id into its argument position.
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

  // Restore the screen if necessary.
  if (preserve) {
    game::TheMouse().Hide();
    TheScreen().visible_view().CopyFromBuffer(base::Rect{x, y, width, height},
                                              back);

    back.clear();

    game::TheMouse().Show();
  }
  return retval;
}

int WWMessageBox::Process(int msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(TextString(msg), b1txt, b2txt, b3txt, preserve);
}

int WWMessageBox::Process(const char* msg, int b1txt, int b2txt, int b3txt,
                          bool preserve) const {
  return Process(msg, TextString(b1txt), TextString(b2txt), TextString(b3txt),
                 preserve);
}

}  // namespace ra
