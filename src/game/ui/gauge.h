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

// Gauge, a bar that shows a value between 0 and a maximum and, with a
// thumb, lets the player drag it, and TriColorGauge, the red, yellow and
// green bar the scenario editor shows an object's health with.

#ifndef CNC_RED_ALERT_GAME_UI_GAUGE_H_
#define CNC_RED_ALERT_GAME_UI_GAUGE_H_

#include <algorithm>

#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"

namespace game {

// A horizontal or vertical bar showing a value from 0 to its maximum, filled
// up to the value from the left or the top, with a thumb at the value that the
// player drags. Without the thumb it only displays, as a progress meter. The
// value moves in whole units, scaled to pixels through Skin::Scale(), so a
// range wider than the bar has values no pixel reaches.
//
// Example:
//   Gauge progress(kProgressId, base::Rect{x, y, width, height});
//   progress.set_has_thumb(false);
//   progress.SetMaximum(100);
//   ...
//   progress.SetValue(percent_done);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class Gauge : public Control {
 public:
  // A gauge reported as ButtonKey(`id`) over `region` of the screen, in
  // pixels, running from 0 to 255 and starting at 0, with a thumb. It lies
  // along the longer side of `region`: vertical when the region is square.
  // It is sticky, so a drag that leaves the bar keeps moving the thumb.
  Gauge(const int id, const base::Rect& region)
      : Control(id, region,
                InputFlags::kLeftHeld | InputFlags::kLeftPress |
                    InputFlags::kLeftRelease,
                true),
        is_horizontal_(region.width() > region.height()) {
    // Set the range directly. SetMaximum and SetValue are virtual --
    // SliderClass overrides both to recalculate the thumb -- so a constructor
    // cannot reach the override, and they would compare against
    // uninitialised members here anyway. SliderClass's own constructor calls
    // Set_Thumb_Size, which does the recalc.
  }

  // Sets the value the full bar stands for, and returns whether it changed.
  // The current value is not clamped to it; the next SetValue() is.
  virtual bool SetMaximum(const int maximum) {
    if (maximum != maximum_) {
      maximum_ = maximum;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  // Sets the value, held between 0 and the maximum, and returns whether it
  // changed. A change redraws the gauge.
  virtual bool SetValue(int value) {
    // Not std::clamp(): a negative maximum would cross the bounds, and 0 wins.
    value = std::max(0, std::min(value, maximum_));
    if (value != value_) {
      value_ = value;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  // The current value, 0 <= value() <= maximum() after any SetValue().
  [[nodiscard]] int value() const { return value_; }

  // Shows the thumb, or hides it and makes the gauge display-only: without a
  // thumb it ignores the mouse. The change shows at the next redraw.
  void set_has_thumb(const bool has_thumb) { has_thumb_ = has_thumb; }

  // How far right of (or below) the thumb's start a press still grabs the
  // thumb rather than jumping it to the mouse, in pixels.
  virtual int ThumbLengthPixels() { return Skin::kGaugeThumbPixels; }

 protected:
  // The length of the thumb DrawThumb() draws, in pixels. What a press may hit
  // is ThumbLengthPixels(), which the skin can make longer.
  static constexpr int kDrawnThumbPixels = 4;

  // Whether the thumb is drawn and the gauge takes the mouse; see
  // set_has_thumb().
  [[nodiscard]] bool has_thumb() const { return has_thumb_; }

  // Whether the bar runs left to right rather than top to bottom; fixed by
  // the region's shape at construction.
  [[nodiscard]] bool is_horizontal() const { return is_horizontal_; }

  // The value of the full bar, in the caller's units.
  [[nodiscard]] int maximum() const { return maximum_; }

  // Whether the bar is filled with Skin::Gauge_Fill_Color() up to the value.
  // A SliderClass clears it, being drawn by its thumb alone.
  void set_colorized(const bool colorized) { colorized_ = colorized; }

  // Draws the sunken bar, its fill and the thumb.
  void Draw(PixelView& view) override {
    Skin::Draw_Gauge_Box(view, x(), y(), width(), height(), false);

    if (colorized_) {
      FillBand(view, BarStart(), ValueToPixel(value_),
               Skin::Gauge_Fill_Color());
    }

    if (has_thumb_) {
      DrawThumb(view);
    }
  }

  // Draws a raised thumb kDrawnThumbPixels long starting at the value's
  // pixel. Near the end of the bar it is pulled back so that it ends on the
  // bar's far edge, and it never starts before the bar.
  virtual void DrawThumb(PixelView& view) {
    const int bar_end = ValueToPixel(maximum_);
    int thumb_start = ValueToPixel(value_);
    if (thumb_start + kDrawnThumbPixels > bar_end) {
      thumb_start = bar_end - 2;
    }
    thumb_start = std::max(thumb_start, BarStart());
    if (is_horizontal_) {
      Skin::Draw_Gauge_Box(view, thumb_start, y(), kDrawnThumbPixels, height(),
                           true);
    } else {
      Skin::Draw_Gauge_Box(view, x(), thumb_start, width(), kDrawnThumbPixels,
                           true);
    }
  }

  // Moves the value to `event_position` on a press, and on every held frame of
  // a drag that began on the gauge, reporting the gauge's ID
  // (Control::Action()) when the value changed. A press or drag step that
  // leaves the value alone notifies the peer only and swallows the event; a
  // release reports the ID. Without a thumb the gauge ignores everything.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              const base::Point event_position) override {
    if (!has_thumb_) {
      return false;
    }

    // The branch below may clear the held bit or end without reaching
    // Control::Action(), so take or release the mouse capture first.
    UpdateMouseCapture(flags);

    // A press starts a drag; a held button only continues one this gauge
    // captured. A button held down from a press elsewhere is ignored.
    const bool pressed = base::Any(flags & InputFlags::kLeftPress);
    if (pressed || (base::Any(flags & InputFlags::kLeftHeld) && HoldsMouse())) {
      // On the press, remember where on the thumb it landed (grab_offset_), so
      // that the drag carries the thumb rather than snapping it to the mouse.
      const int mouse =
          is_horizontal_ ? event_position.x() : event_position.y();
      if (pressed) {
        const int thumb_start = ValueToPixel(value_);
        if (mouse > thumb_start && mouse - thumb_start < ThumbLengthPixels()) {
          grab_offset_ = mouse - thumb_start;
        } else {
          grab_offset_ = 0;
        }

        // PixelToValue() is not the inverse of ValueToPixel() (it reads
        // a pixel one further on, and both round down), so the offset can map
        // to a smaller value than the current one. Shrink it until it maps
        // back to at least value_, so the press alone does not move the
        // thumb back.
        while (grab_offset_ > 0 &&
               PixelToValue(mouse - grab_offset_) < value_) {
          --grab_offset_;
        }
      }

      // An unchanged value still tells the peer (a list's scroll bar
      // re-syncs the list from it), but the event ends here without the
      // gauge's ID.
      if (!SetValue(PixelToValue(mouse - grab_offset_))) {
        NotifyPeer(InputFlags::kNone, key);
        key = engine::window::KN_NONE;
        return true;
      }
    } else {
      // Not dragging: drop the held bit, so that a button held down since a
      // press elsewhere does not reach Control::Action() and report this
      // gauge. A release still reaches it.
      flags &= ~InputFlags::kLeftHeld;
    }
    return Control::Action(flags, key, event_position);
  }

  // The value a mouse at screen coordinate `pixel` (x for a horizontal gauge,
  // y for a vertical one) sets: 0 up to the first pixel inside the bar,
  // maximum_ from its far edge on, scaled down in between.
  [[nodiscard]] int PixelToValue(const int pixel) const {
    const int inside_length = InsideLength();
    // 0 wins when a bar too short for its border crosses the bounds.
    const int offset =
        std::max(0, std::min(pixel - BarStart() - 1, inside_length));
    return Skin::Scale(maximum_, offset, inside_length);
  }

  // The screen coordinate of the last pixel the fill covers at `value`: the
  // bar's near edge at 0 (nothing filled), its last inside pixel at maximum_.
  // The thumb starts there.
  [[nodiscard]] int ValueToPixel(const int value) const {
    return BarStart() + Skin::Scale(InsideLength(), value, maximum_);
  }

  // The bar's near edge along its axis: its left edge, or its top.
  [[nodiscard]] int BarStart() const { return is_horizontal_ ? x() : y(); }

  // The bar's length along its axis inside its one-pixel border.
  [[nodiscard]] int InsideLength() const {
    return (is_horizontal_ ? width() : height()) - 2;
  }

  // Fills the inside of the bar across its breadth, from `from` to `to`
  // along its axis, both inclusive. A band that starts on the bar's near edge
  // starts inside it instead, and one that then ends before it starts (a
  // value or limit too small to cover a pixel) is not drawn: FillRect would
  // order the corners and paint the edge.
  void FillBand(PixelView& view, int from, const int to,
                const engine::gfx::PaletteIndex color) const {
    from = std::max(from, BarStart() + 1);
    if (to < from) {
      return;
    }
    if (is_horizontal_) {
      view.FillRect(
          base::Rect::FromCorners(from, y() + 1, to, y() + height() - 2),
          color);
    } else {
      view.FillRect(
          base::Rect::FromCorners(x() + 1, from, x() + width() - 2, to), color);
    }
  }

 private:
  bool colorized_{true};
  bool has_thumb_{true};
  bool is_horizontal_;

  // 0 <= value_ <= maximum_ after any SetValue().
  int maximum_{255};
  int value_{0};

  // How far past the thumb's start the press that grabbed it was, in pixels,
  // so that dragging keeps the thumb at the same offset under the mouse
  // instead of jumping its start to the pointer. 0 when the press missed the
  // thumb.
  int grab_offset_{0};
};

// A gauge filled pink (the palette's red) up to the red limit, yellow up to
// the yellow limit and green beyond, as a health bar. The fixed colours ignore
// colorized_. The limits must be set after the maximum, which they are
// checked against.
//
// Example (the scenario editor's health bar, 256 at full strength):
//   TriColorGauge health(kHealthId, base::Rect{x, y, width, height});
//   health.SetMaximum(0x100);
//   health.SetRedLimit(0x3f - 1);
//   health.SetYellowLimit(0x7f - 1);
template <WidgetSkin Skin>
class TriColorGauge : public Gauge<Skin> {
 public:
  TriColorGauge(const int id, const base::Rect& region) : Base(id, region) {}

  // Sets the last value drawn red, unless `limit` is outside 0 <= limit < the
  // maximum, which leaves it unchanged. Does not check it against the yellow
  // limit.
  void SetRedLimit(int limit) {
    if (limit >= 0 && limit < this->maximum()) {
      red_limit_ = limit;
      this->FlagToRedraw();
    }
  }

  // Sets the last value drawn yellow, under the same rule as
  // SetRedLimit(). It should not be below the red limit.
  void SetYellowLimit(int limit) {
    if (limit >= 0 && limit < this->maximum()) {
      yellow_limit_ = limit;
      this->FlagToRedraw();
    }
  }

 protected:
  // Draws the bar, sunken or raised while disabled, filled in up to three
  // bands that end at the value, and the thumb.
  void Draw(PixelView& view) override {
    Skin::Draw_Gauge_Box(view, this->x(), this->y(), this->width(),
                         this->height(), this->disabled());

    // The last pixel of each band. A later band starts on the previous band's
    // last pixel, so they overlap by one.
    const int red_end = this->ValueToPixel(red_limit_);
    const int yellow_end = this->ValueToPixel(yellow_limit_);
    const int fill_end = this->ValueToPixel(this->value());

    if (this->value() <= red_limit_) {
      this->FillBand(view, this->BarStart(), fill_end, kPink);
    } else if (this->value() <= yellow_limit_) {
      this->FillBand(view, this->BarStart(), red_end, kPink);
      this->FillBand(view, red_end, fill_end, kYellow);
    } else if (this->value() <= this->maximum()) {
      this->FillBand(view, this->BarStart(), red_end, kPink);
      this->FillBand(view, red_end, yellow_end, kYellow);
      this->FillBand(view, yellow_end, fill_end, kGreen);
    }

    if (this->has_thumb()) {
      this->DrawThumb(view);
    }
  }

 private:
  using Base = Gauge<Skin>;

  // The last values drawn red and yellow; 0 until set.
  int red_limit_{0};
  int yellow_limit_{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_GAUGE_H_
