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

// SliderClass, a scroll bar: the bar beside a list box, and the volume, speed
// and difficulty sliders of the options and setup dialogs.

#ifndef CNC_RED_ALERT_GAME_UI_SLIDER_H_
#define CNC_RED_ALERT_GAME_UI_SLIDER_H_

#include <algorithm>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/gauge.h"
#include "game/ui/input.h"
#include "game/ui/widget_skin.h"

namespace game {

// How a slider is drawn. Both styles draw the same picture, a sunken bar with
// a raised thumb: a slider is never colorized, so the gauge style's fill does
// not show, and no slider hides its thumb. Before the stand-alone slider lost
// its plus and minus buttons the style also chose whether it had them.
enum class SliderStyle {
  kGauge,      // Drawn through Gauge::Draw().
  kSunkenBar,  // Drawn by the slider itself, as in a list box.
};

// A Gauge whose thumb stands for a range of values rather than a point: a
// scroll bar, its thumb as long as the part of a list in view. The value is
// where the thumb starts, from 0 to the maximum less the thumb size, so a
// thumb at the far end covers the last values. A press on the bar off the
// thumb moves it one thumb's length towards the press; a press on the thumb
// drags it.
//
// Example (a list of 40 lines showing 10):
//   SliderClass bar(kBarId, base::Rect{x, y, 8, height},
//                   SliderStyle::kSunkenBar);
//   bar.SetMaximum(40);
//   bar.Set_Thumb_Size(10);
//   bar.SetValue(top_line);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class SliderClass final : public Gauge<Skin> {
  using Base = Gauge<Skin>;

 public:
  // A slider reported as ButtonKey(`id`) over `region`, as a Gauge lies
  // along it, running from 0 to 255 with a thumb one value long.
  SliderClass(int id, const base::Rect& region, SliderStyle style)
      : Base(id, region), style_(style) {
    Set_Thumb_Size(1);
    Recalc_Thumb();

    // The thumb alone shows where a slider is; a fill up to it would only
    // repeat that.
    this->set_colorized(false);
  }
  ~SliderClass() override = default;
  SliderClass(const SliderClass&) = delete;
  SliderClass& operator=(const SliderClass&) = delete;
  SliderClass(SliderClass&&) = delete;
  SliderClass& operator=(SliderClass&&) = delete;

  // Sets how many values the thumb covers, held between 1 and the maximum,
  // and redraws the slider. Does not move the value back if the larger thumb
  // now runs past the end; the thumb is drawn pulled back, and the next
  // SetValue() clamps the value.
  void Set_Thumb_Size(int value) {
    Thumb = std::min(value, this->maximum());
    Thumb = std::max(Thumb, 1);
    this->FlagToRedraw();
    Recalc_Thumb();
  }

  // As Gauge::SetMaximum(), and resizes the thumb to the new range. The thumb
  // size is not clamped to a smaller maximum: set the maximum first, then the
  // thumb size, as every caller does.
  bool SetMaximum(int maximum) override {
    if (Base::SetMaximum(maximum)) {
      Recalc_Thumb();
      return true;
    }
    return false;
  }

  // As Gauge::SetValue(), except that the value stops one thumb size short of
  // the maximum, so the thumb never runs past the end of the bar.
  bool SetValue(int value) override {
    value = std::min(value, this->maximum() - Thumb);
    if (Base::SetValue(value)) {
      Recalc_Thumb();
      return true;
    }
    return false;
  }

  // Moves the value one thumb's length (a page of a list) towards 0 when `up`,
  // else towards the maximum. Returns whether the value changed.
  bool Bump(bool up) {
    return SetValue(up ? this->value() - Thumb : this->value() + Thumb);
  }

  // Moves the value one unit (a line of a list) towards 0 when `up`, else
  // towards the maximum. Returns whether the value changed.
  bool Step(bool up) {
    return SetValue(up ? this->value() - 1 : this->value() + 1);
  }

  // A press anywhere on the drawn thumb grabs it.
  int ThumbLengthPixels() override { return ThumbSize; }

 protected:
  // Draws the sunken bar and the thumb on it.
  void Draw(PixelView& view) override {
    // The gauge style draws the same through Gauge::Draw(); see SliderStyle.
    if (style_ != SliderStyle::kSunkenBar) {
      Base::Draw(view);
      return;
    }
    Skin::Draw_Gauge_Box(view, this->x(), this->y(), this->width(),
                         this->height(), false);
    DrawThumb(view);
  }

  // How many values the thumb covers, in the caller's units (lines of a
  // list): what Bump() moves by, and what the drawn length is scaled from.
  int Thumb = 0;

  // The drawn thumb's length and its start from the slider's near edge (left
  // or top), in pixels; Recalc_Thumb() keeps them in step with the value. The
  // length is at least 4 pixels however many values the bar holds.
  int ThumbSize = 0;
  int ThumbStart = 0;

  bool Action(Gadget::InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
    // A press off the thumb pages towards it, like a scroll bar's track;
    // a press on the thumb goes to Gauge::Action(), which captures the mouse
    // and drags the thumb from then on.
    if (base::Any(flags & Gadget::InputFlags::kLeftPress)) {
      // TODO: The press is judged by where the mouse is now, not where the
      // click happened (`event_position`, which placed it on this gadget):
      // a mouse that moved since can turn a page into a grab or the reverse.
      int mouse = 0;  // Along the slider's axis, in screen pixels.
      int edge = 0;   // The slider's near edge, along the same axis.
      if (this->is_horizontal()) {
        mouse = TheMouse().x();
        edge = this->x();
      } else {
        mouse = TheMouse().y();
        edge = this->y();
      }
      // TODO: ThumbStart counts from the slider's edge, not from inside its
      // border, so this shifts the test one pixel past the drawn thumb: a
      // press on its first pixel pages up, and one on the pixel after its end
      // grabs it.
      edge += 1;

      // Off the thumb: page, and run Gauge::Action() with no events only so
      // that a peer (a list box) re-syncs from the new value. The slider's
      // key is not reported here; the release that follows on the bar
      // reports it. The event stops at this gadget either way.
      if (mouse < edge + ThumbStart) {
        Bump(true);
        Base::Action(Gadget::InputFlags::kNone, key, event_position);
        key = engine::window::KN_NONE;
        return true;
      }
      if (mouse > edge + ThumbStart + ThumbSize) {
        Bump(false);
        Base::Action(Gadget::InputFlags::kNone, key, event_position);
        key = engine::window::KN_NONE;
        return true;
      }
      // On the thumb: the press only starts the drag. The held frames and
      // the release report the key.
      Base::Action(flags, key, event_position);
      key = engine::window::KN_NONE;
      return true;
    }
    return Base::Action(flags, key, event_position);
  }

  // Draws the raised thumb ThumbSize pixels long at ThumbStart, across the
  // slider's breadth.
  void DrawThumb(PixelView& view) override {
    if (this->is_horizontal()) {
      Skin::Draw_Gauge_Box(view, this->x() + ThumbStart, this->y(), ThumbSize,
                           this->height(), true);
    } else {
      Skin::Draw_Gauge_Box(view, this->x(), this->y() + ThumbStart,
                           this->width(), ThumbSize, true);
    }
  }

 private:
  SliderStyle style_;

  // Scales the thumb size and the value to pixels along the slider. The
  // thumb is pulled back to end on the slider's far edge when rounding (or
  // the 4-pixel minimum) would carry it past.
  void Recalc_Thumb() {
    const int length = this->is_horizontal() ? this->width() : this->height();
    const int size = Skin::Scale(length, Thumb, this->maximum());
    ThumbSize = std::max(size, 4);
    const int start = Skin::Scale(length, this->value(), this->maximum());
    ThumbStart = std::min(start, length - ThumbSize);
  }
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_SLIDER_H_
