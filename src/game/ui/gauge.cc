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

#include "game/ui/gauge.h"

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
#include "game/ui/gadget.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"

namespace game {

Gauge::Gauge(const WidgetSkin& skin, const int id, const base::Rect& region)
    : Control(id, region,
              InputFlags::kLeftHeld | InputFlags::kLeftPress |
                  InputFlags::kLeftRelease,
              true),
      skin_(&skin),
      is_horizontal_(region.width() > region.height()) {}

bool Gauge::SetMaximum(const int maximum) {
  if (maximum != maximum_) {
    maximum_ = maximum;
    FlagToRedraw();
    SetValue(value_);
    return true;
  }
  return false;
}

bool Gauge::SetValue(int value) {
  // Not std::clamp(): a negative maximum would cross the bounds, and 0 wins.
  value = std::max(0, std::min(value, maximum_));
  if (value != value_) {
    value_ = value;
    FlagToRedraw();
    return true;
  }
  return false;
}

void Gauge::Draw(PixelView& view) {
  skin().DrawGaugeBox(view, region(), false);

  if (colorized_) {
    DrawFill(view);
  }

  if (has_thumb_) {
    DrawThumb(view);
  }
}

void Gauge::DrawFill(PixelView& view) const {
  FillBand(view, BarStart(), ValueToPixel(value_), skin().GaugeFillColor());
}

Gauge::ThumbSpan Gauge::Thumb() const {
  // The bar's full length is InsideLength() and its two border pixels. Not
  // std::clamp(): on a bar shorter than the thumb the bounds cross, and the
  // near border wins.
  const int last_start = BarStart() + InsideLength() + 2 - kDrawnThumbPixels;
  return {
      .start = std::max(BarStart(), std::min(ValueToPixel(value_), last_start)),
      .length = kDrawnThumbPixels,
      .grab_length = skin().Metrics().gauge_thumb_pixels,
  };
}

void Gauge::DrawThumb(PixelView& view) const {
  const ThumbSpan thumb = Thumb();
  if (is_horizontal_) {
    skin().DrawGaugeBox(
        view, base::Rect{thumb.start, y(), thumb.length, height()}, true);
  } else {
    skin().DrawGaugeBox(
        view, base::Rect{x(), thumb.start, width(), thumb.length}, true);
  }
}

bool Gauge::Action(InputFlags flags, engine::window::KeyNumber& key,
                   const base::Point event_position) {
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

int Gauge::PixelToValue(const int pixel) const {
  // ValueToPixel() never decreases, so search it rather than invert the
  // skin's Scale(), whose rounding differs between the games.
  const auto values = std::views::iota(0, std::max(maximum_, 0));
  const auto first_reaching = std::ranges::partition_point(
      values,
      [this, pixel](const int value) { return ValueToPixel(value) < pixel; });
  // The values count from 0, so the position is the value; past them all it
  // is maximum_.
  return static_cast<int>(first_reaching - values.begin());
}

int Gauge::ValueToPixel(const int value) const {
  return BarStart() + skin().Scale(InsideLength(), value, maximum_);
}

void Gauge::FillBand(PixelView& view, int from, const int to,
                     const engine::gfx::PaletteIndex color) const {
  from = std::max(from, BarStart() + 1);
  if (to < from) {
    return;
  }
  if (is_horizontal_) {
    view.FillRect(
        base::Rect::FromCorners(from, y() + 1, to, y() + height() - 2), color);
  } else {
    view.FillRect(base::Rect::FromCorners(x() + 1, from, x() + width() - 2, to),
                  color);
  }
}

TriColorGauge::TriColorGauge(const WidgetSkin& skin, const int id,
                             const base::Rect& region)
    : Gauge(skin, id, region) {}

void TriColorGauge::SetLimits(const int red, const int yellow) {
  CHECK(0 <= red && red <= yellow && yellow < maximum())
      << "red " << red << ", yellow " << yellow << ", maximum " << maximum();
  red_limit_ = red;
  yellow_limit_ = yellow;
  FlagToRedraw();
}

void TriColorGauge::DrawFill(PixelView& view) const {
  // The last pixel of each band. A later band starts on the previous band's
  // last pixel, so they overlap by one.
  const int red_end = ValueToPixel(red_limit_);
  const int yellow_end = ValueToPixel(yellow_limit_);
  const int fill_end = ValueToPixel(value());

  if (value() <= red_limit_) {
    FillBand(view, BarStart(), fill_end, kPink);
  } else if (value() <= yellow_limit_) {
    FillBand(view, BarStart(), red_end, kPink);
    FillBand(view, red_end, fill_end, kYellow);
  } else {
    FillBand(view, BarStart(), red_end, kPink);
    FillBand(view, red_end, yellow_end, kYellow);
    FillBand(view, yellow_end, fill_end, kGreen);
  }
}

}  // namespace game
