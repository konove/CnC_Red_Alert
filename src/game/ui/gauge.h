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

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/input.h"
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
  Gauge(int id, const base::Rect& region)
      : Control(id, region,
                InputFlags::kLeftHeld | InputFlags::kLeftPress |
                    InputFlags::kLeftRelease,
                true),
        IsHorizontal(region.width() > region.height()) {
    // Set the range directly. SetMaximum and SetValue are virtual --
    // SliderClass overrides both to recalculate the thumb -- so a constructor
    // cannot reach the override, and they would compare against
    // uninitialised members here anyway. SliderClass's own constructor calls
    // Set_Thumb_Size, which does the recalc.
  }

  // Sets the value the full bar stands for, and returns whether it changed.
  // The current value is not clamped to it; the next SetValue() is.
  virtual bool SetMaximum(int maximum) {
    if (maximum != MaxValue) {
      MaxValue = maximum;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  // Sets the value, held between 0 and the maximum, and returns whether it
  // changed. A change redraws the gauge.
  virtual bool SetValue(int value) {
    value = Bound(value, 0, MaxValue);
    if (value != CurValue) {
      CurValue = value;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  [[nodiscard]] virtual int value() const { return CurValue; }

  // Shows the thumb, or hides it and makes the gauge display-only: without a
  // thumb it ignores the mouse. The change shows at the next redraw.
  virtual void set_has_thumb(bool has_thumb) { HasThumb = has_thumb; }

  // How far right of (or below) the thumb's start a press still grabs the
  // thumb rather than jumping it to the mouse, in pixels.
  virtual int ThumbLengthPixels() { return Skin::kGaugeThumbPixels; }

  // Whether the bar is filled with Skin::Gauge_Fill_Color() up to the value.
  // A SliderClass clears it, being drawn by its thumb alone.
  bool IsColorized{true};

 protected:
  // Draws the sunken bar, its fill and the thumb.
  void Draw(PixelView& view) override {
    Skin::Draw_Gauge_Box(view, x(), y(), width(), height(), false);

    if (IsColorized) {
      // The last filled pixel. At a value whose scaled length is 0 it is the
      // bar's own edge, which FillRect would paint (it orders the corners
      // itself), so the fill is skipped.
      const int fill_end = ValueToPixel(CurValue);
      const engine::gfx::PaletteIndex color = Skin::Gauge_Fill_Color();
      if (IsHorizontal) {
        if (fill_end >= x() + 1) {
          view.FillRect(base::Rect::FromCorners(x() + 1, y() + 1, fill_end,
                                                y() + height() - 2),
                        color);
        }
      } else {
        if (fill_end >= y() + 1) {
          view.FillRect(base::Rect::FromCorners(x() + 1, y() + 1,
                                                x() + width() - 2, fill_end),
                        color);
        }
      }
    }

    if (HasThumb) {
      DrawThumb(view);
    }
  }

  // Whether the thumb is drawn and the gauge takes the mouse; see
  // set_has_thumb().
  bool HasThumb{true};

  // Whether the bar runs left to right rather than top to bottom; fixed by
  // the region's shape at construction.
  bool IsHorizontal;

  // The value of the full bar and the current one, in the caller's units;
  // 0 <= CurValue <= MaxValue after any SetValue().
  int MaxValue{255};
  int CurValue{0};

  // How far past the thumb's start the press that grabbed it was, in pixels,
  // so that dragging keeps the thumb at the same offset under the mouse
  // instead of jumping its start to the pointer. 0 when the press missed the
  // thumb.
  int grab_offset_{0};

  // Draws a 4-pixel raised thumb starting at the value's pixel. Near the end
  // of the bar it is pulled back so that it ends on the bar's far edge, and it
  // never starts before the bar.
  virtual void DrawThumb(PixelView& view) {
    int thumb_start = ValueToPixel(CurValue);
    if (thumb_start + 4 > ValueToPixel(MaxValue)) {
      thumb_start = ValueToPixel(MaxValue) - 2;
    }
    const int bar_start = IsHorizontal ? x() : y();
    thumb_start = thumb_start < bar_start ? bar_start : thumb_start;
    if (IsHorizontal) {
      Skin::Draw_Gauge_Box(view, thumb_start, y(), 4, height(), true);
    } else {
      Skin::Draw_Gauge_Box(view, x(), thumb_start, width(), 4, true);
    }
  }

  // Moves the value to the mouse on a press, and on every held frame of a drag
  // that began on the gauge, reporting the gauge's ID (Control::Action()) when
  // the value changed. A press or drag step that leaves the value alone
  // notifies the peer only and swallows the event; a release reports the ID.
  // Without a thumb the gauge ignores everything.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
    if (!HasThumb) {
      return false;
    }

    // The branch below may clear the held bit or end without reaching
    // Control::Action(), so take or release the mouse capture first.
    UpdateMouseCapture(flags);

    // A press starts a drag; a held button only continues one this gauge
    // captured. A button held down from a press elsewhere is ignored.
    if (base::Any(flags & InputFlags::kLeftPress) ||
        (base::Any(flags & InputFlags::kLeftHeld) && HoldsMouse())) {
      // On the press, remember where on the thumb it landed (grab_offset_), so
      // that the drag carries the thumb rather than snapping it to the mouse.
      if (base::Any(flags & InputFlags::kLeftPress)) {
        const int thumb_start = ValueToPixel(CurValue);
        const int press = IsHorizontal ? TheMouse().x() : TheMouse().y();

        if (press > thumb_start && press - thumb_start < ThumbLengthPixels()) {
          grab_offset_ = press - thumb_start;
        } else {
          grab_offset_ = 0;
        }

        int grabbed_value =
            PixelToValue(IsHorizontal ? TheMouse().x() - grab_offset_
                                      : TheMouse().y() - grab_offset_);

        // PixelToValue() is not the inverse of ValueToPixel() (it reads
        // a pixel one further on, and both round down), so the offset can map
        // to a smaller value than the current one. Shrink it until it maps
        // back to at least CurValue, so the press alone does not move the
        // thumb back.
        while (grabbed_value < CurValue && grab_offset_ > 0) {
          grab_offset_--;
          grabbed_value =
              PixelToValue(IsHorizontal ? TheMouse().x() - grab_offset_
                                        : TheMouse().y() - grab_offset_);
        }
      }

      // An unchanged value still tells the peer (a list's scroll bar
      // re-syncs the list from it), but the event ends here without the
      // gauge's ID.
      if (!SetValue(PixelToValue(IsHorizontal
                                     ? TheMouse().x() - grab_offset_
                                     : TheMouse().y() - grab_offset_))) {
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
  // MaxValue from its far edge on, scaled down in between.
  virtual int PixelToValue(int pixel) {
    int inside_length = 0;
    if (IsHorizontal) {
      pixel -= x() + 1;
      inside_length = width();
    } else {
      pixel -= y() + 1;
      inside_length = height();
    }
    inside_length -= 2;
    pixel = Bound(pixel, 0, inside_length);
    return Skin::Scale(MaxValue, pixel, inside_length);
  }

  // The screen coordinate of the last pixel the fill covers at `value`: the
  // bar's near edge at 0 (nothing filled), its last inside pixel at MaxValue.
  // The thumb starts there.
  virtual int ValueToPixel(int value) {
    int inside_length = 0;
    int bar_start = 0;
    if (IsHorizontal) {
      inside_length = width();
      bar_start = x();
    } else {
      inside_length = height();
      bar_start = y();
    }
    inside_length -= 2;
    return bar_start + Skin::Scale(inside_length, value, MaxValue);
  }

  // `original` held between `minval` and `maxval`, minval winning if they
  // cross.
  static int Bound(int original, int minval, int maxval) {
    if (original < minval) {
      return minval;
    }
    if (original > maxval) {
      return maxval;
    }
    return original;
  }
};

// A gauge filled pink (the palette's red) up to the red limit, yellow up to
// the yellow limit and green beyond, as a health bar. The fixed colours ignore
// IsColorized. The limits must be set after the maximum, which they are
// checked against.
//
// Example (the scenario editor's health bar, 256 at full strength):
//   TriColorGauge health(kHealthId, base::Rect{x, y, width, height});
//   health.SetMaximum(0x100);
//   health.SetRedLimit(0x3f - 1);
//   health.SetYellowLimit(0x7f - 1);
template <WidgetSkin Skin>
class TriColorGauge : public Gauge<Skin> {
  using Base = Gauge<Skin>;

 public:
  TriColorGauge(int id, const base::Rect& region) : Base(id, region) {}

  // Sets the last value drawn red, and returns false (changing nothing) unless
  // 0 <= limit < the maximum. Does not check it against the yellow limit.
  virtual bool SetRedLimit(int limit) {
    if (limit >= 0 && limit < this->MaxValue) {
      red_limit_ = limit;
      this->FlagToRedraw();
      return true;
    }
    return false;
  }

  // Sets the last value drawn yellow, under the same rule as
  // SetRedLimit(). It should not be below the red limit.
  virtual bool SetYellowLimit(int limit) {
    if (limit >= 0 && limit < this->MaxValue) {
      yellow_limit_ = limit;
      this->FlagToRedraw();
      return true;
    }
    return false;
  }

 protected:
  // Draws the bar, sunken or raised while disabled, filled in up to three
  // bands that end at the value, and the thumb.
  void Draw(PixelView& view) override {
    const int x = this->x();
    const int y = this->y();
    const int width = this->width();
    const int height = this->height();
    Skin::Draw_Gauge_Box(view, x, y, width, height, this->disabled());

    // The last pixel of each band. A later band starts on the previous band's
    // last pixel, so they overlap by one.
    const int red_end = this->ValueToPixel(red_limit_);
    const int yellow_end = this->ValueToPixel(yellow_limit_);
    const int fill_end = this->ValueToPixel(this->CurValue);
    const int current_value = this->CurValue;

    // A value too small to cover a pixel puts `fill_end` on the bar's near
    // edge, which FillRect would paint (it orders the corners itself), so
    // nothing is filled then.
    const int first_inside = this->IsHorizontal ? x + 1 : y + 1;
    if (fill_end >= first_inside) {
      if (current_value <= red_limit_) {
        if (this->IsHorizontal) {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, fill_end, y + height - 2),
              kPink);
        } else {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, x + width - 2, fill_end),
              kPink);
        }
      } else if (current_value > red_limit_ && current_value <= yellow_limit_) {
        if (this->IsHorizontal) {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, red_end, y + height - 2),
              kPink);
          view.FillRect(
              base::Rect::FromCorners(red_end, y + 1, fill_end, y + height - 2),
              kYellow);
        } else {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, x + width - 2, red_end),
              kPink);
          view.FillRect(
              base::Rect::FromCorners(x + 1, red_end, x + width - 2, fill_end),
              kYellow);
        }
      } else if (current_value > yellow_limit_ &&
                 current_value <= this->MaxValue) {
        if (this->IsHorizontal) {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, red_end, y + height - 2),
              kPink);
          view.FillRect(base::Rect::FromCorners(red_end, y + 1, yellow_end,
                                                y + height - 2),
                        kYellow);
          view.FillRect(base::Rect::FromCorners(yellow_end, y + 1, fill_end,
                                                y + height - 2),
                        kGreen);
        } else {
          view.FillRect(
              base::Rect::FromCorners(x + 1, y + 1, x + width - 2, red_end),
              kPink);
          view.FillRect(base::Rect::FromCorners(x + 1, red_end, x + width - 2,
                                                yellow_end),
                        kYellow);
          view.FillRect(base::Rect::FromCorners(x + 1, yellow_end,
                                                x + width - 2, fill_end),
                        kGreen);
        }
      }
    }

    if (this->HasThumb) {
      this->DrawThumb(view);
    }
  }

  // The last values drawn red and yellow; 0 until set.
  int red_limit_{0};
  int yellow_limit_{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_GAUGE_H_
