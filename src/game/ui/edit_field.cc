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

#include "game/ui/edit_field.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <span>
#include <stdexcept>

#include "base/array.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

EditField::EditField(const WidgetSkin& skin, const int id,
                     const std::span<char> text, const int capacity,
                     const FontId font, const TextPrintType flags,
                     const base::Point position, const int width,
                     const int height, const EditStyle style)
    : Control(id, base::Rect{position.x(), position.y(), width, height},
              InputFlags::kLeftPress),
      skin_(&skin),
      font_(font),
      print_flags_(skin.EditFlags(flags)),
      style_(style),
      buffer_(text),
      color_(skin.EditDefaultColor()) {
  TrimBuffer(capacity);
  Gadget::FlagToRedraw();

  if (height == -1) {
    set_height(FontMaxHeight(skin.FontStyleFor(font_, print_flags_)) +
               skin.Metrics().edit_height_pad);
  }
}

void EditField::SetBuffer(const std::span<char> buffer, const int capacity) {
  buffer_ = buffer;
  TrimBuffer(capacity);
  FlagToRedraw();
}

void EditField::Draw(PixelView& view) {
  DrawBox(view);
  DrawFieldText(view, buffer_.data());
}

bool EditField::Action(InputFlags flags, engine::window::KeyNumber& key,
                       const base::Point event_position) {
  using engine::window::KN_BACKSPACE;
  using engine::window::KN_ESC;
  using engine::window::KN_NONE;
  using engine::window::KN_RETURN;
  if (read_only_) {
    return false;
  }

  // Claim the focus on a left press. Clear the press flag so the click
  // reports no button ID; the redraw has to be asked for by hand, since
  // Gadget::Action() only flags one when an event is left.
  if (base::Any(flags & InputFlags::kLeftPress)) {
    flags &= ~InputFlags::kLeftPress;
    SetFocus();
    FlagToRedraw();
  }

  if (base::Any(flags & InputFlags::kKeyboard) && HasFocus()) {
    // Esc drops the focus without reporting the field's ID; with no flags
    // left, Control::Action() leaves `key` as KN_ESC for the dialog.
    if (key == KN_ESC) {
      ClearFocus();
      flags = InputFlags::kNone;
    } else {
      const auto character = TheKeyboard().TypedCharacter(key);

      // Only printable characters, Return and Backspace go to
      // TypeCharacter(); other keys (arrows, function keys, Tab) and
      // characters past 127, which are negative in a char, are swallowed.
      // So is every key TypeCharacter() takes, which is all but Return:
      // that one stays for Control::Action() to report.
      const bool typeable =
          character >= ' ' || key == KN_RETURN || key == KN_BACKSPACE;
      if (!typeable || TypeCharacter(character)) {
        flags &= ~InputFlags::kKeyboard;
        key = KN_NONE;
      }
    }
  }

  return Control::Action(flags, key, event_position);
}

void EditField::DrawBox(PixelView& view) { skin().DrawEditBox(view, region()); }

void EditField::DrawFieldText(PixelView& view, const char* text) {
  skin().DrawEditText(view, text, base::Point{x(), y()}, width(), color_, font_,
                      print_flags_, HasFocus(), max_length());
}

bool EditField::TypeCharacter(const char character) {
  // Measured from the buffer each time: a drop list or the dialog may have
  // rewritten it since the last key, even while the field has the focus.
  const int length = static_cast<int>(text().size());
  switch (character) {
    // Return false so the field's ID is reported to the dialog.
    case '\r':
      ClearFocus();
      return false;

    case '\b':
      if (length > 0) {
        base::At(buffer_, base::ToSize(length - 1)) = '\0';
        FlagToRedraw();
      }
      break;

    default: {
      // The box keeps a pixel of border on each side free.
      const FontStyle font = skin().FontStyleFor(font_, print_flags_);
      if (StringPixelWidth(font, buffer_.data()) +
              CharPixelWidth(font, character) >=
          width() - 2) {
        break;
      }
      if (length >= max_length()) {
        break;
      }

      // A space gets through whatever the style, but not as the first
      // character, where it would make the text look empty.
      if (character == ' ' ? length == 0 : !StyleAccepts(character)) {
        break;
      }

      // Ask for the redraw by hand: Action() clears the keyboard flag so no
      // ID is reported for the keystroke, and with no event left
      // Gadget::Action() flags nothing.
      base::At(buffer_, base::ToSize(length)) = character;
      base::At(buffer_, base::ToSize(length + 1)) = '\0';
      FlagToRedraw();
      break;
    }
  }
  return true;
}

bool EditField::StyleAccepts(const char character) const {
  return isgraph(character) != 0 &&
         ((style_.numeric && isdigit(character) != 0) ||
          (style_.alpha && isalpha(character) != 0) ||
          (style_.misc && isalnum(character) == 0));
}

void EditField::TrimBuffer(const int capacity) {
  if (buffer_.empty() || capacity <= 0) {
    throw std::invalid_argument("empty edit buffer");
  }
  buffer_ =
      buffer_.first(std::min(buffer_.size(), static_cast<size_t>(capacity)));
  buffer_.back() = '\0';
}

}  // namespace game
