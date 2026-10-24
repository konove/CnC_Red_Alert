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
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/log/check.h"
#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/types.h"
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
// The first button is the highlighted one on entry; Left and Right move the
// highlight in `screen_order`, Enter picks it and Esc picks the last.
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

int MessageDialog::Show(const std::string_view message,
                        const std::span<const std::string_view> labels,
                        const bool restore_screen) const {
  CHECK_LE(std::ssize(labels), 3);
  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(kTextFont, kTextFlags);
  const int button_count = static_cast<int>(std::ssize(labels));

  // The first two buttons share one width, wide enough for either label and
  // never under 60 pixels; the third sizes itself to its own label.
  int button_width = 60;
  for (const std::string_view label : labels | std::views::take(2)) {
    button_width = std::max(button_width, StringPixelWidth(font, label) + 16);
  }
  const int button_height = FontLineHeight(font) + 4;

  // The wrapped message decides the size of the box: 40 pixels of margin on
  // each side of a text column at least 180 wide, 40 above the text for the
  // caption, and 40 below (80 with buttons, for the button row), and the box
  // is never narrower than the buttons side by side. The copy is what gets
  // wrapped, since wrapping writes the line breaks into the text.
  std::string wrapped_message(message);
  int text_width = 0;
  int text_height = 0;
  const int line_count =
      Format_Window_String(font, wrapped_message, 510, text_width, text_height);
  const int box_width =
      std::max({text_width, 180, button_width * button_count}) + 80;
  const int box_height = text_height + (button_count == 0 ? 80 : 120);
  const base::Rect box = base::Rect::CenteredIn(box_width, box_height,
                                                view.width(), view.height());

  // A message of one line is centred in the box; longer ones are set flush
  // left, since centring would centre each line on its own.
  const bool centred = line_count == 1;
  const int text_x = centred ? box.x() + (box.width() / 2) : box.x() + 40;
  const TextPrintType text_flags =
      centred ? kTextFlags | TPF_CENTER : kTextFlags;

  // Only the buttons with a label are built. They sit 30 pixels above the
  // bottom edge: the first on the left (centred when alone), the second on the
  // right, and the third, sized to its own label, centred between them.
  const int button_y = box.bottom() - (button_height + 30);
  std::array<std::optional<game::TextButton>, 3> buttons;
  game::GadgetList button_list;
  for (int index = 0; index < button_count; ++index) {
    game::TextButton& button =
        base::At(buttons, index)
            .emplace(kUiSkin, kButton1Id + index, base::At(labels, index),
                     kButtonFont, kButtonFlags, base::Point{0, button_y},
                     index < 2 ? button_width : -1);
    int x = box.x() + ((box.width() - button.width()) / 2);
    if (index == 0 && button_count > 1) {
      x = box.x() + 40;
    } else if (index == 1) {
      x = box.right() - (button.width() + 40);
    }
    button.SetPosition(base::Point{x, button_y});
    button_list.Add(button);
  }

  // Put the buttons in screen order, left to right, for the input loop, and
  // highlight the first.
  std::vector<game::TextButton*> screen_order;
  for (const int index : {0, 2, 1}) {
    if (std::optional<game::TextButton>& button = base::At(buttons, index)) {
      screen_order.push_back(&*button);
    }
  }
  if (!screen_order.empty()) {
    screen_order.front()->TurnOn();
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

int MessageDialog::Show(const std::string_view message, const int label1,
                        const int label2, const int label3,
                        const bool restore_screen) const {
  // A number without text ends the row: the buttons are the labels before it.
  const std::array<std::string_view, 3> labels = {
      TextStringView(label1), TextStringView(label2), TextStringView(label3)};
  const base::ssize row_length =
      std::ranges::find_if(labels, &std::string_view::empty) - labels.begin();
  return Show(message, std::span(labels).first(base::ToSize(row_length)),
              restore_screen);
}

int MessageDialog::Show(const int message, const int label1, const int label2,
                        const int label3, const bool restore_screen) const {
  return Show(TextStringView(message), label1, label2, label3, restore_screen);
}

}  // namespace ra
