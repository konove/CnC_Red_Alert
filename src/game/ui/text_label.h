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
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/gadget.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Gadget that draws a line of text at its top left corner and takes no
// input. Its region is 1 by 1 pixels: no mouse event is meant for it. The text
// is not copied: the message list points the label at one of its own buffers
// and edits the text there. label_data() holds the fields the message list
// keeps on each label.
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class TextLabel final : public Gadget {
 public:
  // A label at (`x`, `y`) showing `text` in `color` and `font` with
  // `print_flags`.
  // Red Alert's colour is a scheme the label points at, Tiberian Dawn's a
  // palette index, which cannot be marked lifetimebound.
  // NOLINTBEGIN(clang-diagnostic-lifetime-safety-intra-tu-constructor-suggestions)
  TextLabel(const char* text ABSL_ATTRIBUTE_LIFETIME_BOUND, const int x,
            const int y, Skin::TextColor color, Skin::Font font,
            Skin::PrintFlags print_flags)
      : Gadget(base::Rect{x, y, 1, 1}, InputFlags::kNone, false),
        font_(font),
        print_flags_(print_flags),
        text_(text),
        color_(color) {}
  // NOLINTEND(clang-diagnostic-lifetime-safety-intra-tu-constructor-suggestions)

  // The game's own bookkeeping for this label (its timeout, id or segments).
  Skin::LabelData& label_data() ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return label_data_;
  }
  [[nodiscard]] const Skin::LabelData& label_data() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return label_data_;
  }

  // How the text is printed. The message list compares them to tell whether
  // a new message continues an old one.
  [[nodiscard]] Skin::Font font() const { return font_; }
  [[nodiscard]] Skin::PrintFlags print_flags() const { return print_flags_; }

  // The text shown, in a buffer the owner keeps alive and may edit in place.
  [[nodiscard]] const char* text() const { return text_; }
  void set_text(const char* text) { text_ = text; }

  [[nodiscard]] Skin::TextColor color() const { return color_; }
  void set_color(Skin::TextColor color) { color_ = color; }

  // Clips the text to `clip_width` pixels; -1 prints it whole.
  void set_clip_width(const int clip_width) { clip_width_ = clip_width; }

 protected:
  // Prints the text at the label's top left corner, clipped to the clip
  // width. A nullptr text prints nothing.
  void Draw(PixelView& view) override {
    if (text_ == nullptr) {
      return;
    }
    if (clip_width_ == -1) {
      Skin::Print_Label(view, text_, x(), y(), color_, font_, print_flags_);
    } else {
      Skin::Print_Clipped(view, text_, x(), y(), color_, font_, print_flags_,
                          clip_width_);
    }
  }

 private:
  Skin::Font font_;
  Skin::PrintFlags print_flags_;
  const char* text_;
  Skin::TextColor color_;
  // The width the text is clipped to, in pixels; -1 prints it whole.
  int clip_width_{-1};

  // See label_data().
  Skin::LabelData label_data_;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_LABEL_H_
