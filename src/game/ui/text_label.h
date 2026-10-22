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

// TextLabel, a line of text placed among a dialog's gadgets: the
// in-game messages and the chat line being typed, and the scenario editor's
// labels.

#ifndef CNC_RED_ALERT_GAME_UI_TEXT_LABEL_H_
#define CNC_RED_ALERT_GAME_UI_TEXT_LABEL_H_

#include "absl/base/attributes.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Gadget that draws a line of text at its top left corner and takes no
// input. Its region is 1 by 1 pixels: no mouse event is meant for it. The text
// is not copied: the message list points the label at one of its own buffers
// and edits the text there. It prints through its skin's PrintLabel() and
// PrintClipped().
class TextLabel : public Gadget {
 public:
  // A label drawn by `skin`, which must outlive it, at (`x`, `y`) showing
  // `text` in `color` and `font` with `print_flags`.
  // Red Alert's colour is a scheme the label points at, which cannot be marked
  // lifetimebound.
  // NOLINTBEGIN(clang-diagnostic-lifetime-safety-intra-tu-constructor-suggestions)
  TextLabel(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
            const char* text ABSL_ATTRIBUTE_LIFETIME_BOUND, int x, int y,
            TextColor color, FontId font, TextPrintType print_flags);
  // NOLINTEND(clang-diagnostic-lifetime-safety-intra-tu-constructor-suggestions)

  // How the text is printed. The message list compares them to tell whether
  // a new message continues an old one.
  [[nodiscard]] FontId font() const { return font_; }
  [[nodiscard]] TextPrintType print_flags() const { return print_flags_; }

  // The text shown, in a buffer the owner keeps alive and may edit in place.
  [[nodiscard]] const char* text() const { return text_; }
  void set_text(const char* text) { text_ = text; }

  [[nodiscard]] TextColor color() const { return color_; }
  void set_color(const TextColor color) { color_ = color; }

  // Clips the text to `clip_width` pixels; -1 prints it whole.
  void set_clip_width(const int clip_width) { clip_width_ = clip_width; }

 protected:
  // Prints the text at the label's top left corner, clipped to the clip
  // width. A nullptr text prints nothing.
  void Draw(PixelView& view) override;

  [[nodiscard]] const WidgetSkin& skin() const { return *skin_; }

 private:
  const WidgetSkin* skin_;  // Never null.
  FontId font_;
  TextPrintType print_flags_;
  const char* text_;
  TextColor color_;
  // The width the text is clipped to, in pixels; -1 prints it whole.
  int clip_width_{-1};
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_LABEL_H_
