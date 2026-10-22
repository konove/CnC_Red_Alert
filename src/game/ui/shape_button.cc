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

#include "game/ui/shape_button.h"

#include <cstddef>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/keyframe.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

ShapeButton::ShapeButton(const WidgetSkin& skin, const int id) noexcept
    : Button(id, base::Rect{}), skin_(&skin) {}

ShapeButton::ShapeButton(const WidgetSkin& skin, const int id,
                         const std::span<const std::byte> shapes,
                         const base::Point position)
    : Button(id, base::Rect{position.x(), position.y(), 0, 0}), skin_(&skin) {
  SetShapes(shapes);
}

void ShapeButton::SetShapes(const std::span<const std::byte> shapes) {
  shapes_ = shapes;
  set_width(engine::gfx::KeyframeWidth(shapes));
  set_height(engine::gfx::KeyframeHeight(shapes));
}

void ShapeButton::Draw(PixelView& view) {
  if (shapes_.empty()) {
    return;
  }
  skin().DrawShape(view, shapes_, Frame(), x(), y());
}

int ShapeButton::Frame() const {
  if (disabled()) {
    return kDisabledFrame;
  }
  if (shows_on_state_) {
    return is_on() ? kOnFrame : kOffFrame;
  }
  return is_pressed() ? kDownFrame : kUpFrame;
}

}  // namespace game
