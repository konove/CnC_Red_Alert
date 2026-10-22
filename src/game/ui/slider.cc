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

#include "game/ui/slider.h"

#include <algorithm>

#include "base/rect.h"
#include "game/ui/gauge.h"
#include "game/ui/widget_skin.h"

namespace game {

Slider::Slider(const WidgetSkin& skin, const int id, const base::Rect& region)
    : Gauge(skin, id, region) {
  // The thumb alone shows where a slider is; a fill up to it would only
  // repeat that.
  set_colorized(false);
}

void Slider::SetThumbSize(const int size) {
  requested_thumb_size_ = size;
  FlagToRedraw();
  SetValue(value());
}

bool Slider::SetValue(const int value) {
  return Gauge::SetValue(std::min(value, maximum() - ThumbSize()));
}

bool Slider::Page(const bool toward_start) {
  return SetValue(toward_start ? value() - ThumbSize() : value() + ThumbSize());
}

bool Slider::Step(const bool toward_start) {
  return SetValue(toward_start ? value() - 1 : value() + 1);
}

Gauge::ThumbSpan Slider::Thumb() const {
  const int length = ThumbPixels();
  return {.start = BarStart() + ThumbStartPixels(),
          .length = length,
          .grab_length = length};
}

bool Slider::PressOffThumb(const bool toward_start) {
  Page(toward_start);
  return true;
}

int Slider::LengthPixels() const {
  return is_horizontal() ? width() : height();
}

int Slider::ThumbSize() const {
  return std::max(std::min(requested_thumb_size_, maximum()), 1);
}

int Slider::ThumbPixels() const {
  return std::max(skin().Scale(LengthPixels(), ThumbSize(), maximum()), 4);
}

int Slider::ThumbStartPixels() const {
  const int length = LengthPixels();
  return std::min(skin().Scale(length, value(), maximum()),
                  length - ThumbPixels());
}

}  // namespace game
