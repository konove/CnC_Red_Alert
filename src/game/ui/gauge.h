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

// GaugeClass, a bar that shows a value between 0 and a maximum and, with a
// thumb, lets the player drag it, and TriColorGaugeClass, the red, yellow and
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
//   GaugeClass progress(kProgressId, base::Rect{x, y, width, height});
//   progress.Use_Thumb(false);
//   progress.Set_Maximum(100);
//   ...
//   progress.Set_Value(percent_done);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class GaugeClass : public Control {
 public:
  // A gauge reported as ButtonKey(`id`) over `region` of the screen, in
  // pixels, running from 0 to 255 and starting at 0, with a thumb. It lies
  // along the longer side of `region`: vertical when the region is square.
  // It is sticky, so a drag that leaves the bar keeps moving the thumb.
  GaugeClass(int id, const base::Rect& region)
      : Control(id, region,
                InputFlags::kLeftHeld | InputFlags::kLeftPress |
                    InputFlags::kLeftRelease,
                true),
        IsHorizontal(region.width() > region.height()) {
    // Set the range directly. Set_Maximum and Set_Value are virtual --
    // SliderClass overrides both to recalculate the thumb -- so a constructor
    // cannot reach the override, and they would compare against
    // uninitialised members here anyway. SliderClass's own constructor calls
    // Set_Thumb_Size, which does the recalc.
  }

  // Sets the value the full bar stands for, and returns whether it changed.
  // The current value is not clamped to it; the next Set_Value() is.
  virtual bool Set_Maximum(int value) {
    if (value != MaxValue) {
      MaxValue = value;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  // Sets the value, held between 0 and the maximum, and returns whether it
  // changed. A change redraws the gauge.
  virtual bool Set_Value(int value) {
    value = Bound(value, 0, MaxValue);
    if (value != CurValue) {
      CurValue = value;
      FlagToRedraw();
      return true;
    }
    return false;
  }

  [[nodiscard]] virtual int Get_Value() const { return CurValue; }

  // Shows the thumb, or hides it and makes the gauge display-only: without a
  // thumb it ignores the mouse. The change shows at the next redraw.
  virtual void Use_Thumb(bool value) { HasThumb = value; }

  // How far right of (or below) the thumb's start a press still grabs the
  // thumb rather than jumping it to the mouse, in pixels.
  virtual int Thumb_Pixels() { return Skin::kGaugeThumbPixels; }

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
      const int middle = Value_To_Pixel(CurValue);
      const engine::gfx::PaletteIndex color = Skin::Gauge_Fill_Color();
      if (IsHorizontal) {
        if (middle >= x() + 1) {
          view.FillRect(base::Rect::FromCorners(x() + 1, y() + 1, middle,
                                                y() + height() - 2),
                        color);
        }
      } else {
        if (middle >= y() + 1) {
          view.FillRect(base::Rect::FromCorners(x() + 1, y() + 1,
                                                x() + width() - 2, middle),
                        color);
        }
      }
    }

    if (HasThumb) {
      Draw_Thumb(view);
    }
  }

  // Whether the thumb is drawn and the gauge takes the mouse; see Use_Thumb().
  bool HasThumb{true};

  // Whether the bar runs left to right rather than top to bottom; fixed by
  // the region's shape at construction.
  bool IsHorizontal;

  // The value of the full bar and the current one, in the caller's units;
  // 0 <= CurValue <= MaxValue after any Set_Value().
  int MaxValue{255};
  int CurValue{0};

  // How far past the thumb's start the press that grabbed it was, in pixels,
  // so that dragging keeps the thumb at the same offset under the mouse
  // instead of jumping its start to the pointer. 0 when the press missed the
  // thumb.
  int ClickDiff{0};

  // Draws a 4-pixel raised thumb starting at the value's pixel. Near the end
  // of the bar it is pulled back so that it ends on the bar's far edge, and it
  // never starts before the bar.
  virtual void Draw_Thumb(PixelView& view) {
    int thumb = Value_To_Pixel(CurValue);
    if (thumb + 4 > Value_To_Pixel(MaxValue)) {
      thumb = Value_To_Pixel(MaxValue) - 2;
    }
    // TODO: A vertical gauge holds its thumb's y against x(), not y(): one
    // whose left edge is right of its top draws the thumb at y = x(), off the
    // bar. Compare against y() there.
    thumb = thumb < x() ? x() : thumb;
    if (IsHorizontal) {
      Skin::Draw_Gauge_Box(view, thumb, y(), 4, height(), true);
    } else {
      Skin::Draw_Gauge_Box(view, x(), thumb, width(), 4, true);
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
      // On the press, remember where on the thumb it landed (ClickDiff), so
      // that the drag carries the thumb rather than snapping it to the mouse.
      if (base::Any(flags & InputFlags::kLeftPress)) {
        const int curpix = Value_To_Pixel(CurValue);
        const int clickpix = IsHorizontal ? TheMouse().x() : TheMouse().y();

        if (clickpix > curpix && clickpix - curpix < Thumb_Pixels()) {
          ClickDiff = clickpix - curpix;
        } else {
          ClickDiff = 0;
        }

        int testval = Pixel_To_Value(IsHorizontal ? TheMouse().x() - ClickDiff
                                                  : TheMouse().y() - ClickDiff);

        // Pixel_To_Value() is not the inverse of Value_To_Pixel() (it reads
        // a pixel one further on, and both round down), so the offset can map
        // to a smaller value than the current one. Shrink it until it maps
        // back to at least CurValue, so the press alone does not move the
        // thumb back.
        while (testval < CurValue && ClickDiff > 0) {
          ClickDiff--;
          testval = Pixel_To_Value(IsHorizontal ? TheMouse().x() - ClickDiff
                                                : TheMouse().y() - ClickDiff);
        }
      }

      // An unchanged value still tells the peer (a list's scroll bar
      // re-syncs the list from it), but the event ends here without the
      // gauge's ID.
      if (!Set_Value(Pixel_To_Value(IsHorizontal
                                        ? TheMouse().x() - ClickDiff
                                        : TheMouse().y() - ClickDiff))) {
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
  virtual int Pixel_To_Value(int pixel) {
    int maximum = 0;
    if (IsHorizontal) {
      pixel -= x() + 1;
      maximum = width();
    } else {
      pixel -= y() + 1;
      maximum = height();
    }
    maximum -= 2;
    pixel = Bound(pixel, 0, maximum);
    return Skin::Scale(MaxValue, pixel, maximum);
  }

  // The screen coordinate of the last pixel the fill covers at `value`: the
  // bar's near edge at 0 (nothing filled), its last inside pixel at MaxValue.
  // The thumb starts there.
  virtual int Value_To_Pixel(int value) {
    int maximum = 0;
    int start = 0;
    if (IsHorizontal) {
      maximum = width();
      start = x();
    } else {
      maximum = height();
      start = y();
    }
    maximum -= 2;
    return start + Skin::Scale(maximum, value, MaxValue);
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
//   TriColorGaugeClass health(kHealthId, base::Rect{x, y, width, height});
//   health.Set_Maximum(0x100);
//   health.Set_Red_Limit(0x3f - 1);
//   health.Set_Yellow_Limit(0x7f - 1);
template <WidgetSkin Skin>
class TriColorGaugeClass : public GaugeClass<Skin> {
  using Base = GaugeClass<Skin>;

 public:
  TriColorGaugeClass(int id, const base::Rect& region) : Base(id, region) {}

  // Sets the last value drawn red, and returns false (changing nothing) unless
  // 0 <= value < the maximum. Does not check it against the yellow limit.
  virtual bool Set_Red_Limit(int value) {
    if (value >= 0 && value < this->MaxValue) {
      RedLimit = value;
      this->FlagToRedraw();
      return true;
    }
    return false;
  }

  // Sets the last value drawn yellow, under the same rule as
  // Set_Red_Limit(). It should not be below the red limit.
  virtual bool Set_Yellow_Limit(int value) {
    if (value >= 0 && value < this->MaxValue) {
      YellowLimit = value;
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
    const int red = this->Value_To_Pixel(RedLimit);
    const int yellow = this->Value_To_Pixel(YellowLimit);
    const int middle = this->Value_To_Pixel(this->CurValue);
    const int cur = this->CurValue;

    // TODO: Unlike GaugeClass::Draw(), nothing skips the fill when `middle` is
    // the bar's near edge (a value too small to cover a pixel, 0 included):
    // FillRect orders the corners, so it paints the edge and the first inside
    // pixel pink. Skip the fill when middle < x + 1 (y + 1 vertically).
    if (cur <= RedLimit) {
      if (this->IsHorizontal) {
        view.FillRect(
            base::Rect::FromCorners(x + 1, y + 1, middle, y + height - 2),
            kPink);
      } else {
        view.FillRect(
            base::Rect::FromCorners(x + 1, y + 1, x + width - 2, middle),
            kPink);
      }
    } else if (cur > RedLimit && cur <= YellowLimit) {
      if (this->IsHorizontal) {
        view.FillRect(
            base::Rect::FromCorners(x + 1, y + 1, red, y + height - 2), kPink);
        view.FillRect(
            base::Rect::FromCorners(red, y + 1, middle, y + height - 2),
            kYellow);
      } else {
        view.FillRect(base::Rect::FromCorners(x + 1, y + 1, x + width - 2, red),
                      kPink);
        view.FillRect(
            base::Rect::FromCorners(x + 1, red, x + width - 2, middle),
            kYellow);
      }
    } else if (cur > YellowLimit && cur <= this->MaxValue) {
      if (this->IsHorizontal) {
        view.FillRect(
            base::Rect::FromCorners(x + 1, y + 1, red, y + height - 2), kPink);
        view.FillRect(
            base::Rect::FromCorners(red, y + 1, yellow, y + height - 2),
            kYellow);
        view.FillRect(
            base::Rect::FromCorners(yellow, y + 1, middle, y + height - 2),
            kGreen);
      } else {
        view.FillRect(base::Rect::FromCorners(x + 1, y + 1, x + width - 2, red),
                      kPink);
        view.FillRect(
            base::Rect::FromCorners(x + 1, red, x + width - 2, yellow),
            kYellow);
        view.FillRect(
            base::Rect::FromCorners(x + 1, yellow, x + width - 2, middle),
            kGreen);
      }
    }

    if (this->HasThumb) {
      this->Draw_Thumb(view);
    }
  }

  // The last values drawn red and yellow; 0 until set.
  int RedLimit{0};
  int YellowLimit{0};
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_GAUGE_H_
