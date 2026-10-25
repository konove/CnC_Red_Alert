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
#include <optional>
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
#include "game/ui/button_row.h"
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

// The gadget id of the leftmost button; the others follow in screen order.
// The button list reports a click on one as engine::window::ButtonKey(id), in
// place of a key, and a gadget id of 0 means none.
constexpr int kFirstButtonId = 1;

// Runs the box's input loop until the player picks one of `screen_order`'s
// buttons, all of which are in `button_list`, and returns its place from the
// left. The first button is the highlighted one on entry when there are
// several; Left and Right move the highlight, Enter picks it, Esc picks the
// rightmost button and a click the one clicked.
int WaitForPick(game::GadgetList& button_list,
                std::span<game::TextButton* const> screen_order,
                PixelView& view) {
  int highlighted = 0;
  for (;;) {
    // Keep sound, the network and the screen alive while the box waits.
    Call_Back();

    const engine::window::KeyNumber key = button_list.Input(view).key;
    switch (static_cast<int>(key)) {
      case KN_ESC:
        return static_cast<int>(std::ssize(screen_order)) - 1;

      // Only the buttons in the box can be clicked.
      case engine::window::ButtonKey(kFirstButtonId):
      case engine::window::ButtonKey(kFirstButtonId + 1):
      case engine::window::ButtonKey(kFirstButtonId + 2):
        return engine::window::ButtonId(key) - kFirstButtonId;

      case KN_LEFT:
        highlighted = game::StepHighlight(screen_order, highlighted, -1);
        break;

      case KN_RIGHT:
        highlighted = game::StepHighlight(screen_order, highlighted, 1);
        break;

      case KN_RETURN:
        return highlighted;

      default:
        break;
    }
  }
}

}  // namespace

int MessageDialog::Show(const std::string_view message,
                        const std::span<const std::string_view> labels,
                        const bool restore_screen) const {
  CHECK_LE(std::ssize(labels), 3);
  CHECK(std::ranges::none_of(labels, &std::string_view::empty));
  PixelView& view = TheScreen().visible_view();
  const FontStyle font = TextFontStyle(FontType::k6PointGradient, TPF_NOSHADOW);
  const int button_count = static_cast<int>(std::ssize(labels));

  // The layout is in 320x200 pixels, doubled on a 640x400 screen.
  const int scale = view.width() == 320 ? 1 : 2;

  // The outer two buttons share one width, wide enough for either label and
  // never under 30 pixels; a middle one sizes itself to its own label.
  int button_width = 30 * scale;
  if (button_count > 0) {
    button_width = std::max(
        {button_width, StringPixelWidth(font, labels.front()) + (8 * scale),
         StringPixelWidth(font, labels.back()) + (8 * scale)});
  }
  const int button_height = FontLineHeight(font) + (2 * scale);

  // The wrapped message decides the size of the box: 20 pixels of margin on
  // each side of a text column at least 50 wide, and 30 more in height (60
  // with buttons, for the button row) for the caption and the margins. The
  // copy is what gets wrapped, since wrapping writes the line breaks into the
  // text.
  std::string wrapped_message(message);
  int text_width = 0;
  int text_height = 0;
  Format_Window_String(font, wrapped_message, 255 * scale, text_width,
                       text_height);
  const base::Rect box = base::Rect::CenteredIn(
      std::max(text_width, 50 * scale) + (40 * scale),
      text_height + ((button_count == 0 ? 30 : 60) * scale), view.width(),
      view.height());

  // Only the buttons with a label are built, in screen order. They sit 5
  // pixels above the bottom edge: the first on the left (centred when alone),
  // the last on the right, and a middle one centred between them.
  const int button_y = box.bottom() - (button_height + (5 * scale));
  std::array<std::optional<game::TextButton>, 3> buttons;
  std::array<game::TextButton*, 3> screen_order{};
  game::GadgetList button_list;
  for (int place = 0; place < button_count; ++place) {
    const bool middle = button_count == 3 && place == 1;
    game::TextButton& button =
        buttons.at(base::ToSize(place))
            .emplace(kUiSkin, kFirstButtonId + place, base::At(labels, place),
                     FontType::k6PointGradient, TPF_USE_GRAD_PAL | TPF_NOSHADOW,
                     base::Point{0, button_y}, middle ? -1 : button_width);
    int x = box.x() + ((box.width() - button.width()) / 2);
    if (button_count > 1 && place == 0) {
      x = box.x() + (10 * scale);
    } else if (button_count > 1 && place == button_count - 1) {
      x = box.right() - (button.width() + (10 * scale));
    }
    button.SetPosition(base::Point{x, button_y});
    button_list.Add(button);
    screen_order.at(base::ToSize(place)) = &button;
  }
  // The first of two or three buttons is highlighted; a lone button is not,
  // though Enter still picks it.
  if (button_count > 1) {
    screen_order.front()->TurnOn();
  }

  // Draw the box, after saving what it covers when the caller asked for that.
  game::TheMouse().Hide();
  std::vector<uint8_t> saved_screen;
  if (restore_screen) {
    saved_screen.resize(base::ToSize(box.width() * box.height()));
    view.CopyToBuffer(box, saved_screen);
  }
  Dialog_Box(view, box.x(), box.y(), box.width(), box.height());
  Draw_Caption(view, caption_, box.x(), box.y(), box.width());

  // Draw the body of the message, below the caption.
  const TextPrinter body(
      view, {kCcGreen, game::kTransparentBlack, FontType::k6PointGradient,
             TPF_USE_GRAD_PAL | TPF_NOSHADOW});
  body.Print(wrapped_message, {box.x() + (20 * scale), box.y() + (25 * scale)});

  button_list.DrawAll(view);
  game::TheMouse().Show();

  // Wait for a button. A box without buttons stays up for four seconds
  // instead, so that it can be read, then drops the keys pressed meanwhile.
  int picked = -1;
  if (button_count > 0) {
    picked = WaitForPick(
        button_list, std::span(screen_order).first(base::ToSize(button_count)),
        view);
  } else {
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
    view.CopyFromBuffer(box, saved_screen);
    game::TheMouse().Show();
  }
  return picked;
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
