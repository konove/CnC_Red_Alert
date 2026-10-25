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

// The message box: its layout, drawing and input loop.

#include "td/ui/msgbox.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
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
#include "engine/platform/timer.h"
#include "engine/window/hardware_cursor.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_button.h"
#include "td/assets/screen.h"
#include "td/core/defines.h"
#include "td/data/text.h"
#include "td/screens/goptions.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"
#include "td/ui/ui_skin.h"

namespace td {

using enum engine::window::KeyNumber;

namespace {

// Gadget ids of the three buttons. The button list reports a click on one as
// engine::window::ButtonKey(id), in place of a key.
constexpr int kButton1Id = 1;
constexpr int kButton2Id = 2;
constexpr int kButton3Id = 3;

}  // namespace

int MessageDialog::Show(const std::string_view message,
                        const std::span<const std::string_view> labels,
                        const bool restore_screen) const {
  CHECK_LE(std::ssize(labels), 3);
  CHECK(std::ranges::none_of(labels, &std::string_view::empty));
  // The picked button's place from the left, 0 to 2; -1 until one is picked.
  int retval = -1;
  bool process = false;
  engine::window::KeyNumber key = KN_NONE;
  // The gadget id of the picked place, as realval[] maps it; 0 for none yet.
  int selection = 0;
  bool pressed = false;
  // The highlighted button, as an index into buttons[].
  int curbutton = 0;
  // The buttons in screen order, left to right, which Left and Right walk.
  game::TextButton* buttons[3];
  // What the box covered, when `restore_screen` asks for it back.
  std::vector<uint8_t> saved_screen;
  // A gadget id for each place in buttons[], from the left: with three
  // buttons 1, 3, 2. Only the first `button_count` entries are set.
  int realval[5];

  // The layout is in 320x200 pixels, doubled on a 640x400 screen.
  const int scale = TheScreen().visible_view().width() == 320 ? 1 : 2;

  // The labels by gadget id: button 1 on the left, button 2 on the right and,
  // with three, button 3 between them. An empty one means no such button.
  const base::ssize count = std::ssize(labels);
  const std::string_view button1_text =
      count > 0 ? base::At(labels, 0) : std::string_view();
  const std::string_view button2_text =
      count > 1 ? base::At(labels, count - 1) : std::string_view();
  const std::string_view button3_text =
      count > 2 ? base::At(labels, 1) : std::string_view();

  PixelView& view = TheScreen().visible_view();

  // Count the buttons and size them: the first two share one width, wide
  // enough for either label and never under 30 pixels; the third sizes itself
  // to its own label.
  const FontStyle font = TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW);
  int button_width = 0;   // button box_width
  int button_height = 0;  // button box_height
  int button_count = 0;
  if (!button1_text.empty()) {
    button_height = FontLineHeight(font) + (2 * scale);
    button_width = std::max<int>(
        StringPixelWidth(font, button1_text) + (8 * scale), 30 * scale);

    if (!button2_text.empty()) {
      button_count = 2;
      button_width = std::max<int>(
          StringPixelWidth(font, button2_text) + (8 * scale), button_width);

      if (!button3_text.empty()) {
        button_count = 3;
      }

    } else {
      button_count = 1;
    }
  }

  // The wrapped message decides the size of the box: 20 pixels of margin on
  // each side of a text column at least 50 wide, and 30 more in height (60
  // with buttons, for the button row) for the caption and the margins.
  // The copy is what gets wrapped, since wrapping writes the line breaks into
  // the text.
  std::string wrapped_message(message);
  int box_width = 0;
  int box_height = 0;

  Format_Window_String(font, wrapped_message, 255 * scale, box_width,
                       box_height);

  box_width = std::max(box_width, 50 * scale);
  box_width += 40 * scale;
  box_height += button_count == 0 ? 30 * scale : 60 * scale;

  const int x = (TheScreen().visible_view().width() - box_width) / 2;
  const int y = (TheScreen().visible_view().height() - box_height) / 2;

  // All three buttons are built, although only those with a label go into the
  // button list. They sit 5 pixels above the bottom edge: the first on the
  // left (centred when alone), the second on the right, and the third centred
  // between them once its own width is known.
  game::TextButton button1(
      kUiSkin, kButton1Id, button1_text, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{
          x + (button_count == 1 ? (box_width - button_width) / 2 : 10 * scale),
          y + box_height - (button_height + (5 * scale))},
      button_width);

  game::TextButton button2(
      kUiSkin, kButton2Id, button2_text, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{x + box_width - (button_width + (10 * scale)),
                  y + box_height - (button_height + (5 * scale))},
      button_width);

  game::TextButton button3(
      kUiSkin, kButton3Id, button3_text, FontType::k6PointGradient,
      TPF_USE_GRAD_PAL | TPF_NOSHADOW,
      base::Point{0, y + box_height - (button_height + (5 * scale))});
  button3.SetPosition(
      base::Point{x + ((box_width - button3.width()) / 2), button3.y()});

  game::GadgetList button_list;
  curbutton = 0;

  // Add the buttons that have labels and put them in screen order, left to
  // right, for the input loop. The first is highlighted; a lone button is not,
  // though Enter still picks it.
  if (button_count) {
    button_list.Add(button1);
    base::At(buttons, 0) = &button1;
    base::At(realval, 0) = kButton1Id;
    if (button_count > 2) {
      base::At(buttons, 1) = &button3;
      base::At(realval, 1) = kButton3Id;
      button_list.Add(button2);
      button_list.Add(button3);
      base::At(buttons, 2) = &button2;
      base::At(realval, 2) = kButton2Id;
      base::At(buttons, curbutton)->TurnOn();
    } else if (button_count == 2) {
      button_list.Add(button2);
      base::At(buttons, 1) = &button2;
      base::At(realval, 1) = kButton2Id;
      base::At(buttons, curbutton)->TurnOn();
    }
  }

  // Draw the box, after saving what it covers when the caller asked for that.
  const TextPrinter body(
      view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
             TPF_USE_GRAD_PAL | TPF_NOSHADOW});
  game::TheMouse().Hide();
  if (restore_screen) {
    saved_screen.resize(base::ToSize(box_width * box_height));
    TheScreen().visible_view().CopyToBuffer(
        base::Rect{x, y, box_width, box_height}, std::span(saved_screen));
  }
  Dialog_Box(view, x, y, box_width, box_height);
  Draw_Caption(view, caption_, x, y, box_width);

  // Draw the body of the message, below the caption.
  body.Print(wrapped_message, {x + (20 * scale), y + (25 * scale)});
  if (!button_list.empty()) {
    button_list.DrawAll(view);
  }
  game::TheMouse().Show();

  // Wait for a button. A box without buttons stays up for a while instead.
  if (!button_list.empty()) {
    process = true;
    pressed = false;
    while (process) {
      // Keep sound, the network and the screen alive while the box waits.
      Call_Back();

      // Fetch and process input. Every case leaves in `selection` the gadget
      // id realval[] gives a place on the screen, which the switch below turns
      // back into the place, so a click on a button id reads realval[] as if
      // the id were a place: with three buttons, a click on the second (right)
      // button reports place 2 and one on the third (middle) place 1, which is
      // where they are.
      key = button_list.Input(view).key;
      switch (static_cast<int>(key)) {
        case engine::window::ButtonKey(kButton1Id):
          selection = base::At(realval, 0);
          pressed = true;
          break;

        // Esc picks the rightmost button: place 2 when there are three, whose
        // gadget id realval[1] holds.
        case KN_ESC:
          selection =
              base::At(realval, button_count > 2 ? 1 : button_count - 1);
          pressed = true;
          break;

        case engine::window::ButtonKey(kButton2Id):
          selection = base::At(realval, 1);
          pressed = true;
          break;

        case engine::window::ButtonKey(kButton3Id):
          selection = base::At(realval, 2);
          pressed = true;
          break;

        // Move the highlight one button along, wrapping at either end.
        case KN_LEFT:
          if (button_count > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton--;
            if (curbutton < 0) {
              curbutton = button_count - 1;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        case KN_RIGHT:
          if (button_count > 1) {
            base::At(buttons, curbutton)->TurnOff();
            base::At(buttons, curbutton)->FlagToRedraw();

            curbutton++;
            if (curbutton > button_count - 1) {
              curbutton = 0;
            }

            base::At(buttons, curbutton)->TurnOn();
            base::At(buttons, curbutton)->FlagToRedraw();
          }
          break;

        // Enter picks the highlighted place; kButton1Id + place is turned back
        // into the place below.
        case KN_RETURN:
          selection = curbutton + kButton1Id;
          pressed = true;
          break;

        default:
          break;
      }

      // Turn the pick back into its place from the left.
      if (pressed) {
        switch (selection) {
          case kButton1Id:
            retval = 0;
            process = false;
            break;

          case kButton2Id:
            retval = 1;
            process = false;
            break;

          case kButton3Id:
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
    // Keep a box without buttons up for four seconds so that it can be read,
    // then drop the keys pressed meanwhile.
    const engine::platform::Countdown<engine::platform::SystemTickSource> timer{
        int64_t{kTicksPerSecond} * 4};
    while (timer.HasTimeLeft()) {
      Call_Back();
    }
    game::TheKeyboard().Clear();
  }

  // Put back what the box covered, when the caller asked for that.
  if (restore_screen) {
    game::TheMouse().Hide();
    TheScreen().visible_view().CopyFromBuffer(
        base::Rect{x, y, box_width, box_height}, std::span(saved_screen));
    saved_screen.clear();
    game::TheMouse().Show();
  }
  return retval;
}

int MessageDialog::Show(const std::string_view message, const int label1,
                        const int label2, const int label3,
                        const bool restore_screen) const {
  // A number without text ends the row: the buttons are the labels before it.
  const std::array<std::string_view, 3> texts = {
      TextStringView(label1), TextStringView(label2), TextStringView(label3)};
  const base::ssize count =
      std::ranges::find_if(texts, &std::string_view::empty) - texts.begin();
  // Put three in screen order, the third between the first and the second.
  const std::array<std::string_view, 3> labels =
      count == 3 ? std::array{texts.at(0), texts.at(2), texts.at(1)} : texts;
  return Show(message, std::span(labels).first(base::ToSize(count)),
              restore_screen);
}

int MessageDialog::Show(const int message, const int label1, const int label2,
                        const int label3, const bool restore_screen) const {
  return Show(TextStringView(message), label1, label2, label3, restore_screen);
}

}  // namespace td
