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

// ShapeButtonClass, a button drawn from the frames of a shape file: the
// sidebar's repair, sell and map buttons, the scroll arrows of the lists and
// the sidebar strips, and the Westwood Online lobby's icon buttons.

#ifndef CNC_RED_ALERT_GAME_UI_SHAPEBTN_H_
#define CNC_RED_ALERT_GAME_UI_SHAPEBTN_H_

#include <cstddef>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/keyframe.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Button whose looks come from a shape file: frame kUpShape when raised,
// kDownShape while pressed and kDisabledShape while disabled. With
// ReflectButtonState set it shows its on/off state instead, frame 0 when off
// and 1 when on, which is how the sidebar's repair and sell buttons stay lit
// while their mode is active. The button is as big as the shape's frames, and
// it draws them through `Skin::Draw_Shape(view, shapes, frame, x, y)`, the way
// the game draws its interface shapes. The shape file is not copied: it must
// outlive the button, or be replaced with Set_Shape() first.
//
// Example:
//   ShapeButtonClass play(kButtonPlay, MixArchive::RetrieveData("BTN-PL.SHP"),
//                         base::Point{x, y});
//   buttons.Add(play);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonPlay)) StartTheme();
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class ShapeButtonClass final : public Button {
 public:
  // A button with ID 0, no place and no shape: it draws nothing and, being 0
  // by 0 pixels, is never clicked until it gets them.
  ShapeButtonClass() noexcept : Button(0, base::Rect{}) {}
  // A button reported as ButtonKey(`id`) that gets its place and shape later
  // (SetPosition(), Set_Shape()): the sidebar's buttons are static, built
  // before the game data is loaded.
  explicit ShapeButtonClass(int id) noexcept : Button(id, base::Rect{}) {}
  // A button reported as ButtonKey(`id`), with its top left corner at
  // `position`, in screen pixels, and as big as the frames of `shapes`.
  ShapeButtonClass(int id, std::span<const std::byte> shapes,
                   base::Point position)
      : Button(id, base::Rect{position.x(), position.y(), 0, 0}) {
    Set_Shape(shapes);
  }

  // Draws the button from shape file `data` from now on, and makes the button
  // as big as its frames. Empty `data` leaves the button undrawn but keeps the
  // size it had. Does not flag a redraw; the callers that swap shapes on a
  // shown button redraw the whole screen.
  void Set_Shape(std::span<const std::byte> data) {
    ShapeData = data;
    if (!ShapeData.empty()) {
      set_width(engine::gfx::KeyframeWidth(ShapeData));
      set_height(engine::gfx::KeyframeHeight(ShapeData));
    }
  }
  // The shape file the button draws from; empty when it has none.
  std::span<const std::byte> Get_Shape_Data() { return ShapeData; }

  // The frames of the shape file the button shows when it does not reflect
  // its on/off state: raised, pressed, and disabled.
  static constexpr int kUpShape = 0;
  static constexpr int kDownShape = kUpShape + 1;
  static constexpr int kDisabledShape = kDownShape + 1;

  // Show the on/off state (frame 0 or 1) rather than raised or pressed. A
  // disabled button still shows kDisabledShape.
  bool ReflectButtonState = false;

 protected:
  // Draws the frame for the button's state at its top left corner; draws
  // nothing without a shape file.
  void Draw(PixelView& view) override {
    if (ShapeData.empty()) {
      return;
    }
    // Disabled wins over the other states, so a disabled button never looks
    // pressed or lit.
    int shapenum = 0;
    if (disabled()) {
      shapenum = kDisabledShape;
    } else if (!ReflectButtonState) {
      shapenum = is_pressed() ? kDownShape : kUpShape;
    } else {
      shapenum = is_on();
    }
    Skin::Draw_Shape(view, ShapeData, shapenum, x(), y());
  }

  // The shape file holding the button's frames, at the indices above; a view
  // of data the caller keeps alive. Empty when the button has no shape.
  std::span<const std::byte> ShapeData;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_SHAPEBTN_H_
