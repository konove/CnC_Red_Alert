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

// TextButton, the dialogs' buttons that show a line of text: "OK",
// "Cancel", the main menu's choices.

#ifndef CNC_RED_ALERT_GAME_UI_TEXT_BUTTON_H_
#define CNC_RED_ALERT_GAME_UI_TEXT_BUTTON_H_

#include <string>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Button drawn as a raised box with a centered caption, which presses down
// while clicked; the skin chooses the box and the text's look for each state.
// A width or height of -1 sizes the button to its text, 4 pixels wider on
// each side and a pixel taller above and below. The button keeps its own copy
// of the text: a caller that changes what it shows calls SetText().
//
// Example:
//   TextButton ok(kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
//                 base::Point{x, y});
//   buttons.Add(ok);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonOk)) Accept();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class TextButton final : public Button {
 public:
  // A button reported as ButtonKey(`id`), showing `text` in `font` with
  // `print_flags`, its top left corner at `position` and `width` by `height`
  // pixels; -1 for either fits it to the text.
  TextButton(const int id, const std::string_view text, Skin::Font font,
             Skin::PrintFlags print_flags, const base::Point position,
             const int width = -1, const int height = -1)
      : Button(id, base::Rect{position.x(), position.y(), width, height}),
        text_(text),
        font_(font),
        print_flags_(print_flags) {
    if (width == -1) {
      set_width(FittedWidth());
    }
    if (height == -1) {
      set_height(FittedHeight());
    }
  }
  // As above, showing string-table text number `text_id`; the "no text"
  // number leaves the button blank, and as wide as an empty caption.
  TextButton(int id, const int text_id, Skin::Font font,
             Skin::PrintFlags print_flags, base::Point position, int width = -1,
             int height = -1)
      : TextButton(id, TextFor(text_id), font, print_flags, position, width,
                   height) {}

  // Shows a copy of `text` (empty for none) and redraws the button, resizing
  // it to fit the text when `resize`, as a -1 constructor size does.
  void SetText(const std::string_view text, const bool resize = false) {
    text_ = text;
    FlagToRedraw();
    if (resize) {
      set_width(FittedWidth());
      set_height(FittedHeight());
    }
  }
  // Shows text number `text_id`; the game's "no text" number changes
  // nothing, and a number the text table lacks shows no text.
  void SetText(int text_id, const bool resize = false) {
    if (text_id != Skin::kTextNone) {
      SetText(TextFor(text_id), resize);
    }
  }

 protected:
  // Draws the box, then the text on it.
  void Draw(PixelView& view) override {
    DrawBox(view);
    DrawCaption(view);
  }

 private:
  // Draws the box for the button's state: raised, pressed or disabled.
  void DrawBox(PixelView& view) {
    Skin::Draw_Button_Box(view, x(), y(), width(), height(), font_,
                          print_flags_, disabled(), is_pressed());
  }
  // Prints the text centered on the button, a pixel below its top edge, in
  // the look of its state; prints nothing while the button has no text.
  void DrawCaption(PixelView& view) {
    if (!text_.empty()) {
      // The skin prints centered on x, which is a pixel left of the middle.
      Skin::Print_Button_Text(view, text_.c_str(), x() + (width() / 2) - 1,
                              y() + 1, font_, print_flags_, disabled(),
                              is_pressed(), is_on());
    }
  }

  // Text number `text_id`; empty for the "no text" number and for a number
  // the text table lacks.
  static std::string_view TextFor(int text_id) {
    if (text_id == Skin::kTextNone) {
      return {};
    }
    const char* const text = Skin::Text_String(text_id);
    return text != nullptr ? text : std::string_view{};
  }

  // The size that fits the text: 4 pixels beside it on each side, and one
  // above and below a line.
  [[nodiscard]] int FittedWidth() const {
    return Skin::Text_Width(font_, print_flags_, text_.c_str()) + 8;
  }
  [[nodiscard]] int FittedHeight() const {
    return Skin::Text_Height(font_, print_flags_) + 2;
  }

  // The text the button shows; empty for none.
  std::string text_;

  // The font and the print flags the button's text renders with.
  Skin::Font font_;
  Skin::PrintFlags print_flags_;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_BUTTON_H_
