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

// CheckBox, the small square check box the option dialogs and the scenario
// editor use: a Button whose clicks tick and untick it.

#ifndef CNC_RED_ALERT_GAME_UI_CHECKBOX_H_
#define CNC_RED_ALERT_GAME_UI_CHECKBOX_H_

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

// A square check box: a toggle-type Button, so each click flips is_on() before
// the box's ID comes back. The skin draws it ticked or not.
//
// Example:
//   CheckBox box(kUiSkin, kSpeedBuildBoxId, base::Point{x, y});
//   if (options.speed_build) box.TurnOn();
//   buttons.Add(box);
//   ...
//   options.speed_build = box.is_on();
class CheckBox : public Button {
 public:
  // The box's width and height, in pixels.
  static constexpr int kSidePixels = 7;

  // A check box drawn by `skin`, which must outlive it, reported as
  // ButtonKey(`id`), with its top-left corner at `position`, in screen pixels.
  // It starts unticked.
  CheckBox(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
           base::Point position);

 protected:
  // Draws the box ticked while is_on().
  void Draw(PixelView& view) override;

  // The skin that draws the box.
  [[nodiscard]] const WidgetSkin& skin() const { return *skin_; }

 private:
  const WidgetSkin* skin_;  // Never null.
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_CHECKBOX_H_
