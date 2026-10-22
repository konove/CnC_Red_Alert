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

#include "base/rect.h"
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
// NOLINTBEGIN(portability-template-virtual-member-function): see
// StaticWidgetSkin.
template <StaticWidgetSkin Skin>
class Slider final : public Gauge<Skin> {
 public:
  // A slider reported as ButtonKey(`id`) over `region`, as a Gauge lies
  // along it, running from 0 to 255 with a thumb one value long.
  Slider(int id, const base::Rect& region) : Base(id, region) {
    // The thumb alone shows where a slider is; a fill up to it would only
    // repeat that.
    this->set_colorized(false);
  }
  Slider(const Slider&) = delete;
  Slider& operator=(const Slider&) = delete;
  Slider(Slider&&) = delete;
  Slider& operator=(Slider&&) = delete;
  ~Slider() override = default;

  // Sets how many values the thumb covers, held between 1 and the maximum
  // (the size asked for is kept, and the hold follows a later SetMaximum()),
  // pulls the value back so that the thumb ends by the maximum, and redraws
  // the slider.
  void SetThumbSize(const int size) {
    requested_thumb_size_ = size;
    this->FlagToRedraw();
    SetValue(this->value());
  }

  // As Gauge::SetValue(), except that the value stops one thumb size short of
  // the maximum, so the thumb never runs past the end of the bar.
  bool SetValue(const int value) override {
    return Base::SetValue(std::min(value, this->maximum() - ThumbSize()));
  }

  // Moves the value one thumb's length (a page of a list) towards 0 when
  // `toward_start`, else towards the maximum. Returns whether the value
  // changed.
  bool Page(bool toward_start) {
    return SetValue(toward_start ? this->value() - ThumbSize()
                                 : this->value() + ThumbSize());
  }

  // Moves the value one unit (a line of a list) towards 0 when
  // `toward_start`, else towards the maximum. Returns whether the value
  // changed.
  bool Step(bool toward_start) {
    return SetValue(toward_start ? this->value() - 1 : this->value() + 1);
  }

 protected:
  // The drawn thumb, ThumbPixels() long at ThumbStartPixels(), which a press
  // anywhere on grabs.
  [[nodiscard]] Gauge<Skin>::ThumbSpan Thumb() const override {
    const int length = ThumbPixels();
    return {.start = this->BarStart() + ThumbStartPixels(),
            .length = length,
            .grab_length = length};
  }

  // A press off the thumb pages towards it, like a scroll bar's track.
  bool PressOffThumb(const bool toward_start) override {
    Page(toward_start);
    return true;
  }

 private:
  using Base = Gauge<Skin>;

  // The slider's length along its axis, in pixels.
  [[nodiscard]] int LengthPixels() const {
    return this->is_horizontal() ? this->width() : this->height();
  }

  // How many values the thumb covers, in the caller's units (lines of a
  // list): what Page() moves by, and what the drawn length is scaled from.
  // SetThumbSize()'s size, held between 1 and the maximum.
  [[nodiscard]] int ThumbSize() const {
    return std::max(std::min(requested_thumb_size_, this->maximum()), 1);
  }

  // The drawn thumb's length: the thumb size scaled to pixels, at least 4
  // however many values the bar holds.
  [[nodiscard]] int ThumbPixels() const {
    return std::max(
        Skin::Gauge_Scale(LengthPixels(), ThumbSize(), this->maximum()), 4);
  }

  // Where the drawn thumb starts, from the slider's near edge (left or top),
  // in pixels: the value scaled to pixels, pulled back to end on the far
  // edge when rounding (or the 4-pixel minimum) would carry it past.
  [[nodiscard]] int ThumbStartPixels() const {
    const int length = LengthPixels();
    return std::min(Skin::Gauge_Scale(length, this->value(), this->maximum()),
                    length - ThumbPixels());
  }

  // The thumb size SetThumbSize() was last given; ThumbSize() holds it in
  // range.
  int requested_thumb_size_ = 1;
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_SLIDER_H_
