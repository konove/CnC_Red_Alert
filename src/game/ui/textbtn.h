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

// TextButtonClass, the dialogs' buttons that show a line of text: "OK",
// "Cancel", the main menu's choices.

#ifndef CNC_RED_ALERT_GAME_UI_TEXTBTN_H_
#define CNC_RED_ALERT_GAME_UI_TEXTBTN_H_

#include "absl/base/attributes.h"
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
// each side and a pixel taller above and below. The text is not copied: a
// string must outlive the button, or be replaced with Set_Text() first.
//
// Example:
//   TextButtonClass ok(kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
//                      base::Point{x, y});
//   buttons.Add(ok);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonOk)) Accept();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class TextButtonClass final : public Button {
 public:
  // A button with ID 0, no place and no text: 0 by 0 pixels, so it is never
  // clicked until it is given them.
  TextButtonClass()
      : Button(0, base::Rect{}),
        String(nullptr),
        TextFont(Skin::kButtonDefaultFont),
        PrintFlags(Skin::kButtonDefaultFlags) {}
  // A button reported as ButtonKey(`id`), showing `text` in `font` with
  // `style`, its top left corner at `position` and `w` by `h` pixels; -1 for
  // either fits it to the text.
  TextButtonClass(int id, const char* text ABSL_ATTRIBUTE_LIFETIME_BOUND,
                  Skin::Font font, Skin::PrintFlags style, base::Point position,
                  int w = -1, int h = -1)
      : Button(id, base::Rect{position.x(), position.y(), w, h}),
        String(text),
        TextFont(font),
        PrintFlags(style) {
    Size_To_Text(w, h);
  }
  // As above, showing string-table text number `text`; the "no text" number
  // leaves the button blank, and as wide as an empty caption.
  TextButtonClass(int id, int text, Skin::Font font, Skin::PrintFlags style,
                  base::Point position, int w = -1, int h = -1)
      : Button(id, base::Rect{position.x(), position.y(), w, h}),
        String(nullptr),
        TextFont(font),
        PrintFlags(style) {
    Set_Text(text);
    Size_To_Text(w, h);
  }

  // Shows `text` (nullptr for none) and redraws the button, resizing it to
  // fit the text when `resize`, as a -1 constructor size does. The text is not
  // copied.
  void Set_Text(const char* text, bool resize = false) {
    String = text;
    FlagToRedraw();
    if (resize && String) {
      set_width(Skin::Text_Width(TextFont, PrintFlags, String) + 8);
      set_height(Skin::Text_Height(TextFont, PrintFlags) + 2);
    }
  }
  // Shows text number `text`; the game's "no text" number changes nothing.
  void Set_Text(int text, bool resize = false) {
    if (text != Skin::kTextNone) {
      Set_Text(Skin::Text_String(text), resize);
    }
  }
  // Prints the text in `font` with `style` from now on. Neither resizes nor
  // redraws the button.
  void Set_Style(Skin::Font font, Skin::PrintFlags style) {
    TextFont = font;
    PrintFlags = style;
  }

 protected:
  // Draws the box, then the text on it.
  void Draw(PixelView& view) override {
    Draw_Background(view);
    Draw_Text(view, String);
  }

  // Draws the box for the button's state: raised, pressed or disabled.
  void Draw_Background(PixelView& view) {
    Skin::Draw_Button_Box(view, x(), y(), width(), height(), TextFont,
                          PrintFlags, disabled(), is_pressed());
  }
  // Prints `text` centered on the button, a pixel below its top edge, in the
  // look of its state; prints nothing while the button has no text.
  void Draw_Text(PixelView& view, const char* text) {
    if (String) {
      // The skin prints centered on x, which is a pixel left of the middle.
      Skin::Print_Button_Text(view, text, x() + (width() / 2) - 1, y() + 1,
                              TextFont, PrintFlags, disabled(), is_pressed(),
                              is_on());
    }
  }

  // The text the button shows, owned by the caller (a string-table entry or
  // a buffer that outlives the button); nullptr for none.
  const char* String;

  // The font and the print flags the button's text renders with.
  Skin::Font TextFont;
  Skin::PrintFlags PrintFlags;

 private:
  // Applies the -1 ("fit the text") width and height of a constructor.
  void Size_To_Text(int w, int h) {
    if (w == -1) {
      set_width(Skin::Text_Width(TextFont, PrintFlags, String) + 8);
    }
    if (h == -1) {
      set_height(Skin::Text_Height(TextFont, PrintFlags) + 2);
    }
  }
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXTBTN_H_
