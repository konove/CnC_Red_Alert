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

#ifndef CNC_RED_ALERT_GAME_UI_TEXTBTN_H_
#define CNC_RED_ALERT_GAME_UI_TEXTBTN_H_

#include <string>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/control.h"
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
//                      base::Point{x, y});
//   buttons.Add(ok);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonOk)) Accept();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class TextButton final : public Button {
 public:
  // A button with ID 0, no place and no text: 0 by 0 pixels, so it is never
  // clicked until it is given them.
  TextButton()
      : Button(0, base::Rect{}),
        font_(Skin::kButtonDefaultFont),
        print_flags_(Skin::kButtonDefaultFlags) {}
  // A button reported as ButtonKey(`id`), showing `text` in `font` with
  // `print_flags`, its top left corner at `position` and `width` by `height`
  // pixels; -1 for either fits it to the text.
  TextButton(int id, std::string_view text, Skin::Font font,
             Skin::PrintFlags print_flags, base::Point position, int width = -1,
             int height = -1)
      : Button(id, base::Rect{position.x(), position.y(), width, height}),
        text_(text),
        font_(font),
        print_flags_(print_flags) {
    FitToText(width, height);
  }
  // As above, showing string-table text number `text_id`; the "no text"
  // number leaves the button blank, and as wide as an empty caption.
  TextButton(int id, int text_id, Skin::Font font, Skin::PrintFlags print_flags,
             base::Point position, int width = -1, int height = -1)
      : Button(id, base::Rect{position.x(), position.y(), width, height}),
        font_(font),
        print_flags_(print_flags) {
    SetText(text_id);
    FitToText(width, height);
  }

  // Shows a copy of `text` (empty for none) and redraws the button, resizing
  // it to fit the text when `resize`, as a -1 constructor size does.
  void SetText(std::string_view text, bool resize = false) {
    text_ = text;
    FlagToRedraw();
    if (resize) {
      set_width(Skin::Text_Width(font_, print_flags_, text_.c_str()) + 8);
      set_height(Skin::Text_Height(font_, print_flags_) + 2);
    }
  }
  // Shows text number `text_id`; the game's "no text" number changes
  // nothing, and a number the text table lacks shows no text.
  void SetText(int text_id, bool resize = false) {
    if (text_id != Skin::kTextNone) {
      const char* const text = Skin::Text_String(text_id);
      SetText(text != nullptr ? text : "", resize);
    }
  }
  // Prints the text in `font` with `style` from now on. Neither resizes nor
  // redraws the button.
  void Set_Style(Skin::Font font, Skin::PrintFlags style) {
    font_ = font;
    print_flags_ = style;
  }

 protected:
  // Draws the box, then the text on it.
  void Draw(PixelView& view) override {
    DrawBox(view);
    DrawCaption(view, text_.c_str());
  }

  // Draws the box for the button's state: raised, pressed or disabled.
  void DrawBox(PixelView& view) {
    Skin::Draw_Button_Box(view, x(), y(), width(), height(), font_,
                          print_flags_, disabled(), is_pressed());
  }
  // Prints `text` centered on the button, a pixel below its top edge, in the
  // look of its state; prints nothing while the button has no text.
  void DrawCaption(PixelView& view, const char* text) {
    if (!text_.empty()) {
      // The skin prints centered on x, which is a pixel left of the middle.
      Skin::Print_Button_Text(view, text, x() + (width() / 2) - 1, y() + 1,
                              font_, print_flags_, disabled(), is_pressed(),
                              is_on());
    }
  }

  // The text the button shows; empty for none.
  std::string text_;

  // The font and the print flags the button's text renders with.
  Skin::Font font_;
  Skin::PrintFlags print_flags_;

 private:
  // Applies the -1 ("fit the text") `width` and `height` of a constructor.
  void FitToText(int width, int height) {
    if (width == -1) {
      set_width(Skin::Text_Width(font_, print_flags_, text_.c_str()) + 8);
    }
    if (height == -1) {
      set_height(Skin::Text_Height(font_, print_flags_) + 2);
    }
  }
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXTBTN_H_
