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

#include "game/ui/text_button.h"

#include <string>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/font_id.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

TextButton::TextButton(const WidgetSkin& skin, const int id,
                       const std::string_view text, const FontId font,
                       const TextPrintType print_flags,
                       const base::Point position, const int width,
                       const int height)
    : Button(id, base::Rect{position.x(), position.y(), width, height}),
      skin_(&skin),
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

TextButton::TextButton(const WidgetSkin& skin, const int id, const int text_id,
                       const FontId font, const TextPrintType print_flags,
                       const base::Point position, const int width,
                       const int height)
    : TextButton(skin, id, TextFor(skin, text_id), font, print_flags, position,
                 width, height) {}

void TextButton::SetText(const std::string_view text, const bool resize) {
  text_ = text;
  FlagToRedraw();
  if (resize) {
    set_width(FittedWidth());
    set_height(FittedHeight());
  }
}

void TextButton::SetText(const int text_id, const bool resize) {
  if (text_id != WidgetSkin::kTextNone) {
    SetText(TextFor(*skin_, text_id), resize);
  }
}

void TextButton::Draw(PixelView& view) {
  DrawBox(view);
  DrawCaption(view);
}

void TextButton::DrawBox(PixelView& view) const {
  skin_->DrawButtonBox(view, region(), font_, print_flags_, disabled(),
                       is_pressed());
}

void TextButton::DrawCaption(PixelView& view) const {
  if (!text_.empty()) {
    // The skin prints centered on x, which is a pixel left of the middle.
    skin_->PrintButtonText(view, text_,
                           base::Point{x() + (width() / 2) - 1, y() + 1}, font_,
                           print_flags_, disabled(), is_pressed(), is_on());
  }
}

std::string_view TextButton::TextFor(const WidgetSkin& skin,
                                     const int text_id) {
  if (text_id == WidgetSkin::kTextNone) {
    return {};
  }
  const char* const text = skin.TextString(text_id);
  return text != nullptr ? text : std::string_view{};
}

int TextButton::FittedWidth() const {
  return skin_->TextWidth(font_, print_flags_, text_) + 8;
}

int TextButton::FittedHeight() const {
  return skin_->TextHeight(font_, print_flags_) + 2;
}

}  // namespace game
