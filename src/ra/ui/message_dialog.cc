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

#include "ra/ui/message_dialog.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

namespace {

// Gadget ids of the three buttons, one more than their argument position since
// a gadget id of 0 means none. The button list reports a click on one as
// engine::window::ButtonKey(id), in place of a key.
constexpr int kButton1Id = 1;
constexpr int kButton2Id = 2;
constexpr int kButton3Id = 3;

// Runs the box's input loop until the player picks one of `screen_order`'s
// buttons, all of which are in `button_list`, and returns it, shown pressed.
// The first button is the highlighted one on entry when there are several;
// Left and Right move the highlight in `screen_order`, Enter picks it and Esc
// picks the last.
game::TextButton& WaitForPick(game::GadgetList& button_list,
                              std::span<game::TextButton* const> screen_order,
                              PixelView& view) {
  const int button_count = static_cast<int>(std::ssize(screen_order));
  int highlighted = 0;
  game::TextButton* picked = nullptr;
  while (picked == nullptr) {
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
      // Esc picks the rightmost button.
      case KN_ESC:
        picked = screen_order.back();
        break;

      // Only the buttons in the box can be clicked.
      case engine::window::ButtonKey(kButton1Id):
      case engine::window::ButtonKey(kButton2Id):
      case engine::window::ButtonKey(kButton3Id):
        picked = *std::ranges::find_if(
            screen_order,
            [id = engine::window::ButtonId(key)](
                const game::TextButton* button) { return button->id() == id; });
        break;

      // Move the highlight one button along, wrapping at either end.
      case KN_LEFT:
      case KN_RIGHT:
        if (button_count > 1) {
          base::At(screen_order, highlighted)->TurnOff();
          const int step = key == KN_LEFT ? button_count - 1 : 1;
          highlighted = (highlighted + step) % button_count;
          base::At(screen_order, highlighted)->TurnOn();
        }
        break;

      case KN_RETURN:
        picked = base::At(screen_order, highlighted);
        break;

      // Other keys do nothing. The original planned to pick a button by the
      // first letter of its label here, but never did.
      default:
        break;
    }
  }

  // Show the pick: every button raised and unhighlighted, then the picked one
  // pressed and highlighted, all drawn at once.
  for (game::TextButton* button : screen_order) {
    button->TurnOff();
    button->ShowRaised();
  }
  picked->TurnOn();
  picked->ShowPressed();
  game::TheMouse().Hide();
  button_list.DrawAll(view);
  game::TheMouse().Show();
  return *picked;
}

}  // namespace

int MessageDialog::Show(const char* message, const char* label1,
                        const char* label2, const char* label3,
                        bool restore_screen) const {
  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(kTextFont, kTextFlags);

  // A missing or empty label means no such button, and ends the row: the
  // buttons are the labels up to the first missing one.
  const std::array<std::string_view, 3> labels = {
      label1 != nullptr ? label1 : "", label2 != nullptr ? label2 : "",
      label3 != nullptr ? label3 : ""};
  const int button_count = static_cast<int>(
      std::ranges::find_if(labels, &std::string_view::empty) - labels.begin());

  // The first two buttons share one width, wide enough for either label and
  // never under 60 pixels; the third sizes itself to its own label. An empty
  // second label cannot widen the first: its 16 pixels are under the floor.
  const int button_width =
      std::max({60, StringPixelWidth(font, labels.front()) + 16,
                StringPixelWidth(font, labels.at(1)) + 16});
  const int button_height = FontLineHeight(font) + 4;

  // The wrapped message decides the size of the box: 40 pixels of margin on
  // each side of a text column at least 180 wide, 40 above the text for the
  // caption, and 40 below (80 with buttons, for the button row), and the box
  // is never narrower than the buttons side by side. The copy is what gets
  // wrapped, since wrapping writes the line breaks into the text.
  std::string wrapped_message = message != nullptr ? message : "";
  int text_width = 0;
  int text_height = 0;
  const int line_count =
      Format_Window_String(font, wrapped_message, 510, text_width, text_height);
  const int box_width =
      std::max({text_width, 180, button_width * button_count}) + 80;
  const int box_height = text_height + (button_count == 0 ? 80 : 120);
  const base::Rect box{(view.width() - box_width) / 2,
                       (view.height() - box_height) / 2, box_width, box_height};

  // A message of one line is centred in the box; longer ones are set flush
  // left, since centring would centre each line on its own.
  const bool centred = line_count == 1;
  const int text_x = centred ? box.x() + (box.width() / 2) : box.x() + 40;
  const TextPrintType text_flags =
      centred ? kTextFlags | TPF_CENTER : kTextFlags;

  // All three buttons are built, although only those with a label go into the
  // button list. They sit 30 pixels above the bottom edge: the first on the
  // left (centred when alone), the second on the right, and the third centred
  // between them once its own width is known.
  const int button_y = box.bottom() - (button_height + 30);
  game::TextButton button1(
      kUiSkin, kButton1Id, labels.front(), kButtonFont, kButtonFlags,
      base::Point{
          box.x() + (button_count == 1 ? (box.width() - button_width) / 2 : 40),
          button_y},
      button_width);
  game::TextButton button2(
      kUiSkin, kButton2Id, labels.at(1), kButtonFont, kButtonFlags,
      base::Point{box.right() - (button_width + 40), button_y}, button_width);
  game::TextButton button3(kUiSkin, kButton3Id, labels.at(2), kButtonFont,
                           kButtonFlags, base::Point{0, button_y});
  button3.SetPosition(
      base::Point{box.x() + ((box.width() - button3.width()) / 2), button_y});

  // Add the buttons that have labels, then put them in screen order, left to
  // right, for the input loop. The first is highlighted; a lone button is not,
  // though Enter still picks it.
  std::array<game::TextButton*, 3> buttons = {&button1, &button2, &button3};
  const auto screen_order =
      std::span(buttons).first(base::ToSize(button_count));
  game::GadgetList button_list;
  for (game::TextButton* button : screen_order) {
    button_list.Add(*button);
  }
  if (button_count == 3) {
    std::swap(buttons.at(1), buttons.at(2));
  }
  if (button_count > 1) {
    buttons.front()->TurnOn();
  }

  // Draw the box, after saving what it covers when the caller asked for that.
  game::TheMouse().Hide();
  std::vector<uint8_t> saved_screen;
  if (restore_screen) {
    saved_screen.resize(base::ToSize(box.width() * box.height()));
    view.CopyToBuffer(box, saved_screen);
  }
  Dialog_Box(box.x(), box.y(), box.width(), box.height());
  Draw_Caption(view, caption_, box.x(), box.y(), box.width());

  // Draw the body of the message.
  const TextPrinter body(view, {Get_Color_Scheme(), game::kTransparentBlack,
                                kTextFont, text_flags});
  body.Print(wrapped_message, {text_x, box.y() + 40});

  button_list.DrawAll(view);
  game::TheMouse().Show();

  // Wait for a button. A box without buttons returns at once, dropping any
  // keys pressed before it went up.
  int picked_index = -1;
  if (screen_order.empty()) {
    game::TheKeyboard().Clear();
  } else {
    picked_index =
        WaitForPick(button_list, screen_order, view).id() - kButton1Id;
  }

  // Restore the screen if necessary.
  if (restore_screen) {
    game::TheMouse().Hide();
    view.CopyFromBuffer(box, saved_screen);
    game::TheMouse().Show();
  }
  return picked_index;
}

int MessageDialog::Show(const int message, const int label1, const int label2,
                        const int label3, const bool restore_screen) const {
  return Show(TextString(message), label1, label2, label3, restore_screen);
}

int MessageDialog::Show(const char* message, const int label1, const int label2,
                        const int label3, const bool restore_screen) const {
  return Show(message, TextString(label1), TextString(label2),
              TextString(label3), restore_screen);
}

}  // namespace ra
