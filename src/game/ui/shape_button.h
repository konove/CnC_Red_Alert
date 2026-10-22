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

// ShapeButton, a button drawn from the frames of a shape file: the
// sidebar's repair, sell and map buttons, the scroll arrows of the lists and
// the sidebar strips, and the Westwood Online lobby's icon buttons.

#ifndef CNC_RED_ALERT_GAME_UI_SHAPE_BUTTON_H_
#define CNC_RED_ALERT_GAME_UI_SHAPE_BUTTON_H_

#include <cstddef>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/keyframe.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/button.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Button whose looks come from a shape file: frame kUpFrame when raised,
// kDownFrame while pressed and kDisabledFrame while disabled. With
// set_shows_on_state(true) it shows its on/off state instead, frame kOffFrame
// or kOnFrame, which is how the sidebar's repair and sell buttons stay lit
// while their mode is active. The button is as big as the shape's frames, and
// it draws them through `Skin::Draw_Shape(view, shapes, frame, x, y)`, the way
// the game draws its interface shapes. The shape file is not copied: it must
// outlive the button, or be replaced with SetShapes() first.
//
// Example:
//   ShapeButton play(kButtonPlay, MixArchive::RetrieveData("BTN-PL.SHP"),
//                    base::Point{x, y});
//   buttons.Add(play);
//   ...
//   if (buttons.Input(view).key == ButtonKey(kButtonPlay)) StartTheme();
// NOLINTBEGIN(portability-template-virtual-member-function): see
// StaticWidgetSkin.
template <StaticWidgetSkin Skin>
class ShapeButton final : public Button {
 public:
  // The frames of the shape file the button shows when it does not reflect
  // its on/off state: raised, pressed, and disabled.
  static constexpr int kUpFrame = 0;
  static constexpr int kDownFrame = 1;
  static constexpr int kDisabledFrame = 2;
  // The frames a button that reflects its on/off state shows.
  static constexpr int kOffFrame = 0;
  static constexpr int kOnFrame = 1;

  // A button reported as ButtonKey(`id`) that gets its place and shape later
  // (SetPosition(), SetShapes()): the sidebar's buttons are static, built
  // before the game data is loaded.
  explicit ShapeButton(const int id) noexcept : Button(id, base::Rect{}) {}
  // A button reported as ButtonKey(`id`), with its top left corner at
  // `position`, in screen pixels, and as big as the frames of `shapes`.
  ShapeButton(const int id, const std::span<const std::byte> shapes,
              const base::Point position)
      : Button(id, base::Rect{position.x(), position.y(), 0, 0}) {
    SetShapes(shapes);
  }

  // Draws the button from shape file `shapes` from now on, and makes the button
  // as big as its frames: 0 by 0 pixels, undrawn and never clicked, when
  // `shapes` is empty. Does not flag a redraw; the callers that swap shapes on
  // a shown button redraw the whole screen.
  void SetShapes(const std::span<const std::byte> shapes) {
    shapes_ = shapes;
    set_width(engine::gfx::KeyframeWidth(shapes));
    set_height(engine::gfx::KeyframeHeight(shapes));
  }

  // Has the button show its on/off state (kOffFrame or kOnFrame) rather than
  // raised or pressed. A disabled button still shows kDisabledFrame.
  void set_shows_on_state(const bool shows_on_state) {
    shows_on_state_ = shows_on_state;
  }

 protected:
  // Draws the frame for the button's state at its top left corner; draws
  // nothing without a shape file.
  void Draw(PixelView& view) override {
    if (shapes_.empty()) {
      return;
    }
    Skin::Draw_Shape(view, shapes_, Frame(), x(), y());
  }

 private:
  // The frame for the button's state. Disabled wins over the other states, so
  // a disabled button never looks pressed or lit.
  [[nodiscard]] int Frame() const {
    if (disabled()) {
      return kDisabledFrame;
    }
    if (shows_on_state_) {
      return is_on() ? kOnFrame : kOffFrame;
    }
    return is_pressed() ? kDownFrame : kUpFrame;
  }

  // See set_shows_on_state().
  bool shows_on_state_ = false;

  // The shape file holding the button's frames, at the indices above; a view
  // of data the caller keeps alive. Empty when the button has no shape.
  std::span<const std::byte> shapes_;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_SHAPE_BUTTON_H_
