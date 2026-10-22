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

#include "game/ui/text_label.h"

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

TextLabel::TextLabel(const WidgetSkin& skin, const char* text, const int x,
                     const int y, const TextColor color, const FontId font,
                     const TextPrintType print_flags)
    : Gadget(base::Rect{x, y, 1, 1}, InputFlags::kNone, false),
      skin_(&skin),
      font_(font),
      print_flags_(print_flags),
      text_(text),
      color_(color) {}

void TextLabel::Draw(PixelView& view) {
  if (text_ == nullptr) {
    return;
  }
  const base::Point at{x(), y()};
  if (clip_width_ == -1) {
    skin().PrintLabel(view, text_, at, color_, font_, print_flags_);
  } else {
    skin().PrintClipped(view, text_, at, color_, font_, print_flags_,
                        clip_width_);
  }
}

}  // namespace game
