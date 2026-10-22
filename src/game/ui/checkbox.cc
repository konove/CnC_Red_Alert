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

#include "game/ui/checkbox.h"

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

CheckBox::CheckBox(const WidgetSkin& skin, const int id,
                   const base::Point position)
    : Button(id,
             base::Rect{position.x(), position.y(), kSidePixels, kSidePixels}),
      skin_(&skin) {
  set_toggles(true);
}

void CheckBox::Draw(PixelView& view) {
  skin().DrawCheckBox(view, region(), is_on());
}

}  // namespace game
