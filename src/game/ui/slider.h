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

// Slider, a scroll bar: the bar beside a list box, and the volume, speed
// and difficulty sliders of the options and setup dialogs.

#ifndef CNC_RED_ALERT_GAME_UI_SLIDER_H_
#define CNC_RED_ALERT_GAME_UI_SLIDER_H_

#include <algorithm>

#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/gauge.h"
#include "game/ui/widget_skin.h"

namespace game {

// A Gauge whose thumb stands for a range of values rather than a point: a
// scroll bar, its thumb as long as the part of a list in view. The value is
// where the thumb starts, from 0 to the maximum less the thumb size, so a
// thumb at the far end covers the last values. A press on the bar off the
// thumb moves it one thumb's length towards the press; a press on the thumb
// drags it.
//
// Example (a list of 40 lines showing 10):
//   Slider bar(kBarId, base::Rect{x, y, 8, height});
//   bar.SetMaximum(40);
//   bar.SetThumbSize(10);
//   bar.SetValue(top_line);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class Slider final : public Gauge<Skin> {
 public:
  // A slider reported as ButtonKey(`id`) over `region`, as a Gauge lies
  // along it, running from 0 to 255 with a thumb one value long.
  Slider(int id, const base::Rect& region) : Base(id, region) {
    SetThumbSize(1);

    // The thumb alone shows where a slider is; a fill up to it would only
    // repeat that.
    this->set_colorized(false);
  }
  Slider(const Slider&) = delete;
  Slider& operator=(const Slider&) = delete;
  Slider(Slider&&) = delete;
  Slider& operator=(Slider&&) = delete;
  ~Slider() override = default;

  // Sets how many values the thumb covers, held between 1 and the maximum,
  // and redraws the slider. Does not move the value back if the larger thumb
  // now runs past the end; the thumb is drawn pulled back, and the next
  // SetValue() clamps the value.
  void SetThumbSize(int size) {
    thumb_size_ = std::max(std::min(size, this->maximum()), 1);
    this->FlagToRedraw();
  }

  // As Gauge::SetValue(), except that the value stops one thumb size short of
  // the maximum, so the thumb never runs past the end of the bar. The thumb
  // size is not clamped to a smaller maximum: set the maximum first, then the
  // thumb size, as every caller does.
  bool SetValue(int value) override {
    return Base::SetValue(std::min(value, this->maximum() - thumb_size_));
  }

  // Moves the value one thumb's length (a page of a list) towards 0 when
  // `toward_start`, else towards the maximum. Returns whether the value
  // changed.
  bool Page(bool toward_start) {
    return SetValue(toward_start ? this->value() - thumb_size_
                                 : this->value() + thumb_size_);
  }

  // Moves the value one unit (a line of a list) towards 0 when
  // `toward_start`, else towards the maximum. Returns whether the value
  // changed.
  bool Step(bool toward_start) {
    return SetValue(toward_start ? this->value() - 1 : this->value() + 1);
  }

  // A press anywhere on the drawn thumb grabs it.
  int ThumbLengthPixels() override { return ThumbPixels(); }

 protected:
  bool Action(Gadget::InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
    // A press off the thumb pages towards it, like a scroll bar's track;
    // a press on the thumb goes to Gauge::Action(), which captures the mouse
    // and drags the thumb from then on.
    if (base::Any(flags & Gadget::InputFlags::kLeftPress)) {
      // Where the click happened, not where the mouse is by now, from the
      // slider's near edge along its axis, in pixels.
      const int offset =
          (this->is_horizontal() ? event_position.x() : event_position.y()) -
          this->BarStart();
      const int thumb_start = ThumbStartPixels();
      const bool before_thumb = offset < thumb_start;
      if (before_thumb || offset >= thumb_start + ThumbPixels()) {
        // Off the thumb: page, and run Gauge::Action() with no events only so
        // that a peer (a list box) re-syncs from the new value. The slider's
        // key is not reported here; the release that follows on the bar
        // reports it.
        Page(before_thumb);
        flags = Gadget::InputFlags::kNone;
      }
      // On the thumb the press only starts the drag; the held frames and the
      // release report the key. The event stops at this gadget either way.
      Base::Action(flags, key, event_position);
      key = engine::window::KN_NONE;
      return true;
    }
    return Base::Action(flags, key, event_position);
  }

  // Draws the raised thumb ThumbPixels() long at ThumbStartPixels(), across
  // the slider's breadth.
  void DrawThumb(PixelView& view) override {
    const int thumb_start = ThumbStartPixels();
    if (this->is_horizontal()) {
      Skin::Draw_Gauge_Box(view, this->x() + thumb_start, this->y(),
                           ThumbPixels(), this->height(), true);
    } else {
      Skin::Draw_Gauge_Box(view, this->x(), this->y() + thumb_start,
                           this->width(), ThumbPixels(), true);
    }
  }

 private:
  using Base = Gauge<Skin>;

  // The slider's length along its axis, in pixels.
  [[nodiscard]] int LengthPixels() const {
    return this->is_horizontal() ? this->width() : this->height();
  }

  // The drawn thumb's length: the thumb size scaled to pixels, at least 4
  // however many values the bar holds.
  [[nodiscard]] int ThumbPixels() const {
    return std::max(Skin::Scale(LengthPixels(), thumb_size_, this->maximum()),
                    4);
  }

  // Where the drawn thumb starts, from the slider's near edge (left or top),
  // in pixels: the value scaled to pixels, pulled back to end on the far
  // edge when rounding (or the 4-pixel minimum) would carry it past.
  [[nodiscard]] int ThumbStartPixels() const {
    const int length = LengthPixels();
    return std::min(Skin::Scale(length, this->value(), this->maximum()),
                    length - ThumbPixels());
  }

  // How many values the thumb covers, in the caller's units (lines of a
  // list): what Page() moves by, and what the drawn length is scaled from.
  int thumb_size_ = 0;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_SLIDER_H_
