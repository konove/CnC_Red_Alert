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

#include "absl/base/attributes.h"
#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/font_id.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Button drawn as a raised box with a centered caption, which presses down
// while clicked; its skin chooses the box and the text's look for each
// state. A width or height of -1 sizes the button to its text, 4 pixels wider
// on each side and a pixel taller above and below. The button keeps its own
// copy of the text: a caller that changes what it shows calls SetText().
//
// Example:
//   TextButton ok(kUiSkin, kButtonOk, TXT_OK, kButtonFont, kButtonFlags,
//                 base::Point{x, y});
//   buttons.Add(ok);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonOk)) Accept();
class TextButton final : public Button {
 public:
  // A button drawn by `skin`, which must outlive it, reported as
  // ButtonKey(`id`), showing `text` in `font` with `print_flags`, its top left
  // corner at `position` and `width` by `height` pixels; -1 for either fits
  // it to the text.
  TextButton(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
             std::string_view text, FontId font, TextPrintType print_flags,
             base::Point position, int width = -1, int height = -1);
  // As above, showing string-table text number `text_id`; the "no text"
  // number leaves the button blank, and as wide as an empty caption.
  // The analysis cannot follow the skin through the delegated constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  TextButton(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
             int text_id, FontId font, TextPrintType print_flags,
             base::Point position, int width = -1, int height = -1);

  // Shows a copy of `text` (empty for none) and redraws the button, resizing
  // it to fit the text when `resize`, as a -1 constructor size does.
  void SetText(std::string_view text, bool resize = false);
  // Shows text number `text_id`; the game's "no text" number changes
  // nothing, and a number the text table lacks shows no text.
  void SetText(int text_id, bool resize = false);

 protected:
  // Draws the box, then the text on it.
  void Draw(PixelView& view) override;

 private:
  // Draws the box for the button's state: raised, pressed or disabled.
  void DrawBox(PixelView& view) const;
  // Prints the text centered on the button, a pixel below its top edge, in
  // the look of its state; prints nothing while the button has no text.
  void DrawCaption(PixelView& view) const;

  // Text number `text_id` in `skin`; empty for the "no text" number and for a
  // number the text table lacks.
  static std::string_view TextFor(const WidgetSkin& skin, int text_id);

  // The size that fits the text: 4 pixels beside it on each side, and one
  // above and below a line.
  [[nodiscard]] int FittedWidth() const;
  [[nodiscard]] int FittedHeight() const;

  // The skin that draws the box and the caption and measures the text.
  [[nodiscard]] const WidgetSkin& skin() const { return *skin_; }

  const WidgetSkin* skin_;  // Never null.

  // The text the button shows; empty for none.
  std::string text_;

  // The font and the print flags the button's text renders with.
  FontId font_;
  TextPrintType print_flags_;
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_BUTTON_H_
