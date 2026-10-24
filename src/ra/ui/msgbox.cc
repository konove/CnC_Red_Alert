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
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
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
int WWMessageBox::Process(const char* message, const char* label1,
                          const char* label2, const char* label3,
                          bool restore_screen) const {
  int picked_index = -1;
  int picked_id = 0;
  // The buttons in screen order, left to right, for Left and Right to step
  // through; button_ids holds each one's id.
  std::array<game::TextButton*, 3> buttons = {};
  std::vector<uint8_t> saved_screen;
  // The box needs drawing on the next pass of the loop.
  bool needs_redraw = true;
  std::array<int, 3> button_ids = {};

  // A missing or empty button text means no such button.
  const std::string_view button1_text = label1 != nullptr ? label1 : "";
  const std::string_view button2_text = label2 != nullptr ? label2 : "";
  const std::string_view button3_text = label3 != nullptr ? label3 : "";

  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(kTextFont, kTextFlags);

  // Count the buttons and size them. The first two share one width, wide
  // enough for either label and never under 60 pixels; the third sizes itself
  // to its own label.
  int button_width = 0;
  int button_height = 0;
  int button_count = 0;
  if (!button1_text.empty()) {
    button_height = FontLineHeight(font) + 4;
    button_width = std::max(StringPixelWidth(font, button1_text) + 16, 30 * 2);

    if (!button2_text.empty()) {
      button_count = 2;
      button_width =
          std::max(StringPixelWidth(font, button2_text) + 16, button_width);

      if (!button3_text.empty()) {
        button_count = 3;
      }

    } else {
      button_count = 1;
    }
  }

  // The wrapped message decides the size of the box: 40 pixels of margin on
  // each side, 40 above it for the caption, and 40 below (80 with buttons, for
  // the button row). The copy is what gets wrapped, since wrapping writes the
  // line breaks into the text.
  std::string wrapped_message = message != nullptr ? message : "";
  int box_width = 0;
  int box_height = 0;
  const int line_count =
      Format_Window_String(font, wrapped_message, 510, box_width, box_height);
  TextPrintType text_flags = kTextFlags;

  box_width = std::max(box_width, 180);
  box_width += 80;
  box_height += button_count == 0 ? 80 : 120;

  // Make sure the box is wide enough for the buttons side by side.
  box_width = std::max((button_width * button_count) + 80, box_width);

  const int box_x = (TheScreen().visible_view().width() - box_width) / 2;
  const int box_y = (TheScreen().visible_view().height() - box_height) / 2;
  int text_x = box_x + 40;

  // A message of one line is centred in the box; longer ones are set flush
  // left, since centring would centre each line on its own.
  if (line_count == 1) {
    text_x = box_x + (box_width / 2);
    text_flags = text_flags | TPF_CENTER;
  }

  // All three buttons are built, although only those with a label go into the
  // button list. They sit 30 pixels above the bottom edge.
  // DOS BUILD GERMAN BUTTONS NEED TO ONE ON TOP OF THE OTHER  VG 11/6/96
  game::TextButton button1(
      kUiSkin, BUTTON_1, button1_text, kButtonFont, kButtonFlags,
      base::Point{
          box_x + (button_count == 1 ? (box_width - button_width) / 2 : 40),
          box_y + box_height - (button_height + 30)},
      button_width);

  // Right button.
  game::TextButton button2(
      kUiSkin, BUTTON_2, button2_text, kButtonFont, kButtonFlags,
      base::Point{box_x + box_width - (button_width + 40),
                  box_y + box_height - (button_height + 30)},
      button_width);

  // Centre button, centred on its own width once that is known.
  game::TextButton button3(
      kUiSkin, BUTTON_3, button3_text, kButtonFont, kButtonFlags,
      base::Point{0, box_y + box_height - (button_height + 30)});
  button3.SetPosition(
      base::Point{box_x + ((box_width - button3.width()) / 2), button3.y()});

  game::GadgetList button_list;
  int highlighted = 0;

  // Add the buttons that have labels and highlight the first. A lone button is
  // not highlighted, though Enter still picks it.
  if (button_count > 0) {
    button_list.Add(button1);
    buttons.front() = &button1;
    button_ids.front() = BUTTON_1;
    if (button_count > 2) {
      buttons.at(1) = &button3;
      button_ids.at(1) = BUTTON_3;
      button_list.Add(button2);
      button_list.Add(button3);
      buttons.at(2) = &button2;
      button_ids.at(2) = BUTTON_2;
      base::At(buttons, highlighted)->TurnOn();
    } else {
      if (button_count == 2) {
        button_list.Add(button2);
        buttons.at(1) = &button2;
        button_ids.at(1) = BUTTON_2;
        base::At(buttons, highlighted)->TurnOn();
      }
    }
  }

  // Draw the box, after saving what it covers when the caller asked for that.
  game::TheMouse().Hide();
  if (restore_screen) {
    saved_screen.resize(base::ToSize(box_width * box_height));
    TheScreen().visible_view().CopyToBuffer(
        base::Rect{box_x, box_y, box_width, box_height}, saved_screen);
  }
  Dialog_Box(box_x, box_y, box_width, box_height);
  Draw_Caption(view, caption_, box_x, box_y, box_width);

  // Draw the body of the message.
  const TextPrinter body(view, {Get_Color_Scheme(), game::kTransparentBlack,
                                kTextFont, text_flags});
  body.Print(wrapped_message, {text_x, box_y + 40});

  // Draw the buttons.
  if (!button_list.empty()) {
    button_list.DrawAll(view);
  }
  game::TheMouse().Show();

  // Wait for a button. A box without buttons returns at once, dropping any
  // keys pressed before it went up.
  if (!button_list.empty()) {
    bool waiting = true;
    bool button_picked = false;
    while (waiting) {
      // Redraws the whole box, which has just been drawn above, once on the
      // first pass; nothing sets `needs_redraw` again.
      if (needs_redraw) {
        needs_redraw = false;

        game::TheMouse().Hide();
        Dialog_Box(box_x, box_y, box_width, box_height);
        Draw_Caption(view, caption_, box_x, box_y, box_width);

        // Draw the body of the message.
        body.Print(wrapped_message, {text_x, box_y + 40});

        // Redraw the buttons.
        if (!button_list.empty()) {
          button_list.DrawAll(view);
        }
        game::TheMouse().Show();
      }

      // Keep sound, the network and the screen alive while the box waits; this
      // is also where WOL may set the cancel flag checked below.
      ServiceRealTime();

      // Fetch and process input.
      engine::window::KeyNumber key = button_list.Input(view).key;
      // A cancel requested from outside the loop (see the class comment) is
      // taken as Esc.
      //	I really hate to do this, but...      ajw
      if (TheGameState().cancel_msgbox()) {
        TheGameState().cancel_msgbox() = false;
        key = KN_ESC;
      }
      switch (static_cast<int>(key)) {
        // Esc picks the rightmost button: button_ids' last entry.
        case KN_ESC:
          picked_id = base::At(button_ids, button_count - 1);
          button_picked = true;

          break;

        case BUTTON_1 | BUTTON_FLAG:
          picked_id = button_ids.front();
          button_picked = true;
          break;

        case BUTTON_2 | BUTTON_FLAG:
          if (button_count > 2) {
            picked_id = button_ids.at(2);
          } else {
            picked_id = button_ids.at(1);
          }
          button_picked = true;
          break;

        case BUTTON_3 | BUTTON_FLAG:
          picked_id = button_ids.at(1);
          button_picked = true;
          break;

        case KN_LEFT:
          if (button_count > 1) {
            base::At(buttons, highlighted)->TurnOff();
            base::At(buttons, highlighted)->FlagToRedraw();

            highlighted--;
            if (highlighted < 0) {
              highlighted = button_count - 1;
            }

            base::At(buttons, highlighted)->TurnOn();
            base::At(buttons, highlighted)->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (button_count > 1) {
            base::At(buttons, highlighted)->TurnOff();
            base::At(buttons, highlighted)->FlagToRedraw();

            highlighted++;
            if (highlighted > button_count - 1) {
              highlighted = 0;
            }

            base::At(buttons, highlighted)->TurnOn();
            base::At(buttons, highlighted)->FlagToRedraw();
          }
          break;

        case KN_RETURN:
          picked_id = base::At(button_ids, highlighted);
          button_picked = true;
          break;

        // Other keys do nothing. The original planned to pick a button by the
        // first letter of its label here, but never did.
        default:
          break;
      }

      if (button_picked) {
        // Show the pick: every button raised and unhighlighted, then the
        // picked one pressed and highlighted, all drawn at once.
        auto* raised =
            dynamic_cast<game::TextButton*>(button_list.Extract(BUTTON_1));
        if (raised != nullptr) {
          raised->TurnOff();
          raised->ShowRaised();
        }
        raised = dynamic_cast<game::TextButton*>(button_list.Extract(BUTTON_2));
        if (raised != nullptr) {
          raised->TurnOff();
          raised->ShowRaised();
        }
        raised = dynamic_cast<game::TextButton*>(button_list.Extract(BUTTON_3));
        if (raised != nullptr) {
          raised->TurnOff();
          raised->ShowRaised();
        }

        if (picked_id == BUTTON_1 || picked_id == BUTTON_2 ||
            picked_id == BUTTON_3) {
          auto* button =
              dynamic_cast<game::TextButton*>(button_list.Extract(picked_id));
          if (button != nullptr) {
            button->TurnOn();
            button->ShowPressed();
          }
        }
        game::TheMouse().Hide();
        button_list.DrawAll(view, true);
        game::TheMouse().Show();

        // Translate the picked button's id into its argument position.
        switch (picked_id) {
          case BUTTON_1:
            picked_index = 0;
            waiting = false;
            break;

          case BUTTON_2:
            picked_index = 1;
            waiting = false;
            break;

          case BUTTON_3:
            picked_index = 2;
            waiting = false;
            break;
          default:
            break;
        }

        button_picked = false;
      }
    }

  } else {
    game::TheKeyboard().Clear();
  }

  // Restore the screen if necessary.
  if (restore_screen) {
    game::TheMouse().Hide();
    TheScreen().visible_view().CopyFromBuffer(
        base::Rect{box_x, box_y, box_width, box_height}, saved_screen);

    saved_screen.clear();

    game::TheMouse().Show();
  }
  return picked_index;
}

int WWMessageBox::Process(int message, int label1, int label2, int label3,
                          bool restore_screen) const {
  return Process(TextString(message), label1, label2, label3, restore_screen);
}

int WWMessageBox::Process(const char* message, int label1, int label2,
                          int label3, bool restore_screen) const {
  return Process(message, TextString(label1), TextString(label2),
                 TextString(label3), restore_screen);
}

}  // namespace ra
