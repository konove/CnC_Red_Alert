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
#include <ranges>

#include "absl/log/check.h"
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
// value moves in whole units, scaled to pixels through Skin::Gauge_Scale(), so
// a range wider than the bar has values no pixel reaches.
//
// Example:
//   Gauge progress(kProgressId, base::Rect{x, y, width, height});
//   progress.set_has_thumb(false);
//   progress.SetMaximum(100);
//   ...
//   progress.SetValue(percent_done);
// NOLINTBEGIN(portability-template-virtual-member-function): see
// StaticWidgetSkin.
template <StaticWidgetSkin Skin>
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
        is_horizontal_(region.width() > region.height()) {}

  // Sets the value the full bar stands for, pulls the value back under it
  // through SetValue(), and returns whether the maximum changed.
  virtual bool SetMaximum(const int maximum) {
    if (maximum != maximum_) {
      maximum_ = maximum;
      FlagToRedraw();
      SetValue(value_);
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

  // The current value, 0 <= value() <= maximum() once either is set.
  [[nodiscard]] int value() const { return value_; }

  // Shows the thumb, or hides it and makes the gauge display-only: without a
  // thumb it ignores the mouse. The change shows at the next redraw.
  void set_has_thumb(const bool has_thumb) { has_thumb_ = has_thumb; }

 protected:
  // Where the thumb lies along the bar, in screen pixels (x for a horizontal
  // gauge, y for a vertical one).
  struct ThumbSpan {
    int start;        // its first pixel
    int length;       // how many pixels it is drawn over
    int grab_length;  // how many pixels from `start` a press grabs it
  };

  // The length of the thumb a Gauge draws, in pixels.
  static constexpr int kDrawnThumbPixels = 4;

  // Whether the thumb is drawn and the gauge takes the mouse; see
  // set_has_thumb().
  [[nodiscard]] bool has_thumb() const { return has_thumb_; }

  // Whether the bar runs left to right rather than top to bottom; fixed by
  // the region's shape at construction.
  [[nodiscard]] bool is_horizontal() const { return is_horizontal_; }

  // The value of the full bar, in the caller's units.
  [[nodiscard]] int maximum() const { return maximum_; }

  // Whether Draw() fills the bar up to the value (DrawFill()). A Slider
  // clears it, being drawn by its thumb alone.
  void set_colorized(const bool colorized) { colorized_ = colorized; }

  // Draws the sunken bar, its fill and the thumb.
  void Draw(PixelView& view) override {
    Skin::Draw_Gauge_Box(view, x(), y(), width(), height(), false);

    if (colorized_) {
      DrawFill(view);
    }

    if (has_thumb_) {
      DrawThumb(view);
    }
  }

  // Fills the inside of the bar up to the value with
  // Skin::Gauge_Fill_Color().
  virtual void DrawFill(PixelView& view) const {
    FillBand(view, BarStart(), ValueToPixel(value_), Skin::Gauge_Fill_Color());
  }

  // The thumb that DrawThumb() draws and a press grabs. A Gauge's starts at
  // the value's pixel, held on the bar: near its end the thumb is pulled back
  // to end on the far border, and it never starts before the near one. It is
  // drawn kDrawnThumbPixels long, and a press up to Skin::kGaugeThumbPixels
  // from its start grabs it.
  [[nodiscard]] virtual ThumbSpan Thumb() const {
    // The bar's full length is InsideLength() and its two border pixels. Not
    // std::clamp(): on a bar shorter than the thumb the bounds cross, and the
    // near border wins.
    const int last_start = BarStart() + InsideLength() + 2 - kDrawnThumbPixels;
    return {
        .start =
            std::max(BarStart(), std::min(ValueToPixel(value_), last_start)),
        .length = kDrawnThumbPixels,
        .grab_length = Skin::kGaugeThumbPixels,
    };
  }

  // Acts on a press that missed the thumb, `toward_start` when it landed
  // before it. Returns whether it handled the press; if not, as here, the
  // press jumps the thumb to the mouse and drags it from there.
  virtual bool PressOffThumb(bool /*toward_start*/) { return false; }

  // Draws the raised Thumb() across the bar's breadth.
  void DrawThumb(PixelView& view) const {
    const ThumbSpan thumb = Thumb();
    if (is_horizontal_) {
      Skin::Draw_Gauge_Box(view, thumb.start, y(), thumb.length, height(),
                           true);
    } else {
      Skin::Draw_Gauge_Box(view, x(), thumb.start, width(), thumb.length, true);
    }
  }

  // Moves the value to `event_position` on a press, and on every held frame of
  // a drag that began on the gauge, reporting the gauge's ID
  // (Control::Action()) when the value changed. A press on the Thumb() grabs
  // it where it landed; one off it goes to PressOffThumb() first. A press or
  // drag step that leaves the value alone notifies the peer only and swallows
  // the event; a release reports the ID. Without a thumb the gauge ignores
  // everything.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              const base::Point event_position) override {
    if (!has_thumb_) {
      return false;
    }

    // Where the event happened along the bar: for a press, where the click
    // was, not where the mouse is by now.
    const int mouse = is_horizontal_ ? event_position.x() : event_position.y();
    const bool pressed = base::Any(flags & InputFlags::kLeftPress);
    if (pressed) {
      const ThumbSpan thumb = Thumb();
      const bool before_thumb = mouse < thumb.start;
      if (!before_thumb && mouse < thumb.start + thumb.grab_length) {
        // On the thumb: remember where the press landed from the value's
        // pixel, which the drag maps back to a value, so that the drag
        // carries the thumb rather than snapping it to the mouse, and the
        // value stays until the mouse moves.
        grab_offset_ = mouse - ValueToPixel(value_);
      } else if (PressOffThumb(before_thumb)) {
        // Handled without a drag. Run Control::Action() with no events only
        // so that a peer (a list box) re-syncs from the new value; the
        // gauge's key is not reported here, and the release that follows
        // reports it.
        UpdateMouseCapture(InputFlags::kNone);
        Control::Action(InputFlags::kNone, key, event_position);
        key = engine::window::KN_NONE;
        return true;
      } else {
        grab_offset_ = 0;
      }
    }

    // The branch below may clear the held bit or end without reaching
    // Control::Action(), so take or release the mouse capture first.
    UpdateMouseCapture(flags);

    // A press starts a drag; a held button only continues one this gauge
    // captured. A button held down from a press elsewhere is ignored.
    if (pressed || (base::Any(flags & InputFlags::kLeftHeld) && HoldsMouse())) {
      // Where the thumb's start goes. When the range is wider than the bar,
      // several values share a pixel; while the thumb stays on the value's
      // pixel the value is left alone, so that grabbing the thumb does not
      // snap it to the first of them.
      const int thumb_pixel = mouse - grab_offset_;

      // An unchanged value still tells the peer (a list's scroll bar
      // re-syncs the list from it), but the event ends here without the
      // gauge's ID.
      if (thumb_pixel == ValueToPixel(value_) ||
          !SetValue(PixelToValue(thumb_pixel))) {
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
  // y for a vertical one) sets: the smallest whose fill reaches `pixel`, so
  // that ValueToPixel() takes it back to `pixel` when some value ends there.
  // 0 up to the bar's near edge, maximum_ from its last inside pixel on.
  [[nodiscard]] int PixelToValue(const int pixel) const {
    // ValueToPixel() never decreases, so search it rather than invert the
    // skin's Gauge_Scale(), whose rounding differs between the games.
    const auto values = std::views::iota(0, std::max(maximum_, 0));
    const auto first_reaching = std::ranges::partition_point(
        values,
        [this, pixel](const int value) { return ValueToPixel(value) < pixel; });
    // The values count from 0, so the position is the value; past them all it
    // is maximum_.
    return static_cast<int>(first_reaching - values.begin());
  }

  // The screen coordinate of the last pixel the fill covers at `value`: the
  // bar's near edge at 0 (nothing filled), its last inside pixel at maximum_.
  // The thumb starts there.
  [[nodiscard]] int ValueToPixel(const int value) const {
    return BarStart() + Skin::Gauge_Scale(InsideLength(), value, maximum_);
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

  // How far past the value's pixel the press that grabbed the thumb was, in
  // pixels, so that dragging keeps the thumb at the same offset under the
  // mouse instead of jumping its start to the pointer. 0 when the press
  // missed the thumb.
  int grab_offset_{0};
};

// A gauge filled pink (the palette's red) up to the red limit, yellow up to
// the yellow limit and green beyond, as a health bar, in place of
// Skin::Gauge_Fill_Color().
//
// Example (the scenario editor's health bar, 256 at full strength):
//   TriColorGauge health(kHealthId, base::Rect{x, y, width, height});
//   health.SetMaximum(0x100);
//   health.SetLimits(0x3f - 1, 0x7f - 1);
template <StaticWidgetSkin Skin>
class TriColorGauge : public Gauge<Skin> {
 public:
  TriColorGauge(const int id, const base::Rect& region) : Base(id, region) {}

  // Sets the last values drawn red and yellow. CHECKs that
  // 0 <= red <= yellow < the maximum, so set the maximum first.
  void SetLimits(const int red, const int yellow) {
    CHECK(0 <= red && red <= yellow && yellow < this->maximum())
        << "red " << red << ", yellow " << yellow << ", maximum "
        << this->maximum();
    red_limit_ = red;
    yellow_limit_ = yellow;
    this->FlagToRedraw();
  }

 protected:
  // Fills the inside of the bar in up to three bands that end at the value.
  void DrawFill(PixelView& view) const override {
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
    } else {
      this->FillBand(view, this->BarStart(), red_end, kPink);
      this->FillBand(view, red_end, yellow_end, kYellow);
      this->FillBand(view, yellow_end, fill_end, kGreen);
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
