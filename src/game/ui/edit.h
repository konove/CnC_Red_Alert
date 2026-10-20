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

// EditField, the one-line text field of the dialogs and the scenario editor,
// and EditStyle, the characters it accepts.

#ifndef CNC_RED_ALERT_GAME_UI_EDIT_H_
#define CNC_RED_ALERT_GAME_UI_EDIT_H_

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string_view>

#include "absl/base/attributes.h"
#include "base/array.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/input.h"
#include "game/ui/widget_skin.h"

namespace game {

// Which typed characters an EditField accepts. A space is accepted whatever
// the style, except as the first character.
struct EditStyle {
  bool alpha;      // Accept letters.
  bool numeric;    // Accept digits.
  bool misc;       // Accept printable characters that are neither.
  bool uppercase;  // Turn letters to upper case before filtering.
};

// A one-line text field. A click gives it the focus; while it has the focus
// the keys typed edit its text, Backspace deletes the last character, Return
// drops the focus and reports ButtonKey(id()), and Esc drops the focus and
// passes the Esc key on. Characters can only be added at the end, and only
// while they fit in the buffer and inside the box.
//
// The field does not own its text: it edits the caller's null-terminated
// buffer in place, and the caller reads the result from that buffer (or
// text()) when the dialog ends.
//
// Example:
//   char name[12] = "";
//   EditField name_edit(kNameId, name, sizeof(name), font, flags,
//                       base::Point{x, y}, width, -1, EditField::kAlpha);
//   buttons.Add(name_edit);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class EditField : public Control {
 public:
  using EditStyle = game::EditStyle;

  static constexpr EditStyle kAlphanumeric{
      .alpha = true,
      .numeric = true,
      .misc = true,
      .uppercase = false,
  };
  static constexpr EditStyle kNumeric{
      .alpha = false,
      .numeric = true,
      .misc = false,
      .uppercase = false,
  };
  static constexpr EditStyle kAlpha{
      .alpha = true,
      .numeric = false,
      .misc = false,
      .uppercase = false,
  };

  // A field reported as ButtonKey(`id`), with its top-left corner at
  // `position`, editing `text` in place. Only the first `capacity` bytes of
  // `text` are used, the null terminator included; the last of them is set to
  // '\0', cutting the text short if it was longer. A `height` of -1 is
  // the font's height plus the skin's padding; a `width` of -1 fits the
  // starting text, or `capacity` - 1 wide characters when it is empty. Throws
  // std::invalid_argument if `text` is empty or `capacity` is not positive.
  EditField(int id, std::span<char> text ABSL_ATTRIBUTE_LIFETIME_BOUND,
            int capacity, Skin::Font font, Skin::PrintFlags flags,
            base::Point position, int width = -1, int height = -1,
            EditStyle style = kAlphanumeric)
      : Control(id, base::Rect{position.x(), position.y(), width, height},
                InputFlags::kLeftPress),
        TextFont(font),
        TextFlags(Skin::Edit_Flags(flags)),
        style_(style),
        String(PrepareEditBuffer(text, capacity)),
        MaxLength(static_cast<int>(String.size()) - 1),
        Color(Skin::Edit_Default_Color()) {
    Gadget::FlagToRedraw();

    if (width == -1 || height == -1) {
      const FontStyle font_style = Skin::FontStyleFor(TextFont, TextFlags);
      if (height == -1) {
        set_height(FontMaxHeight(font_style) + Skin::kEditHeightPad);
      }
      if (width == -1) {
        if (!std::string_view(String.data()).empty()) {
          set_width(StringPixelWidth(font_style, String.data()) + 6);
        } else {
          // Room for one 'X' more than MaxLength, so ordinary text reaches
          // MaxLength before TypeCharacter()'s width check stops it.
          // CharPixelWidth() already includes the spacing, so it is counted
          // twice here, as it always was.
          set_width(((CharPixelWidth(font_style, 'X') + font_style.x_spacing) *
                     (MaxLength + 1)) +
                    2);
        }
      }
    }
  }
  ~EditField() override = default;
  EditField(const EditField&) = delete;
  EditField& operator=(const EditField&) = delete;
  EditField(EditField&&) = delete;
  EditField& operator=(EditField&&) = delete;

  // Edits `buffer` from now on, as the constructor does with its text: only
  // its first `capacity` bytes are used, the last of them set to '\0'. Does
  // not copy; `buffer` must outlive this field. The field keeps its size.
  virtual void SetBuffer(std::span<char> buffer, int capacity) {
    String = PrepareEditBuffer(buffer, capacity);
    MaxLength = static_cast<int>(String.size()) - 1;
    FlagToRedraw();
  }
  // The buffer being edited, cut to the bytes the field uses, and its text.
  std::span<char> buffer() { return String; }
  [[nodiscard]] virtual std::string_view text() const { return String.data(); }
  // Draws the text in `color` from now on.
  void set_color(Skin::TextColor color) { Color = color; }

  // A read-only field ignores every click and key, and so never takes the
  // focus; it still draws its text.
  void set_read_only(bool read_only) { read_only_ = read_only; }
  // The most characters the text can hold, the terminator not counted.
  [[nodiscard]] int Get_Max_Length() const { return MaxLength; }

 protected:
  // Draws through DrawBox() and DrawText(), which the subclasses
  // override.
  void Draw(PixelView& view) override {
    DrawBox(view);
    DrawText(view, String.data());
  }

  Skin::Font TextFont;         // The font the text renders in.
  Skin::PrintFlags TextFlags;  // Text rendering style (alignment, colour).
  EditStyle style_{};          // The characters typing may add.

  // The caller's buffer, cut to the bytes the field uses; its last byte is
  // always '\0'.
  std::span<char> String;
  int MaxLength;  // String.size() - 1: the most characters the text holds.

  Skin::TextColor Color;  // Colour the text is drawn in.

  // A left press takes the focus and reports no ID. A key while focused goes
  // to TypeCharacter(); the keys it uses are consumed (`key` becomes KN_NONE),
  // and Return is left for Control::Action() to report as ButtonKey(id()).
  // Esc drops the focus and leaves `key` for the dialog.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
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
        if (character >= ' ' || key == KN_RETURN || key == KN_BACKSPACE) {
          // GadgetList sets kKeyboard only on events with no mouse bits, so
          // the release test is always true here.
          if ((!base::Any(flags & InputFlags::kLeftRelease) &&
               !base::Any(flags & InputFlags::kRightRelease)) &&
              TypeCharacter(character)) {
            flags &= ~InputFlags::kKeyboard;
            key = KN_NONE;
          }
        } else {
          flags &= ~InputFlags::kKeyboard;
          key = KN_NONE;
        }
      }
    }

    return Control::Action(flags, key, event_position);
  }

  // Draws the box behind the text.
  virtual void DrawBox(PixelView& view) {
    Skin::Draw_Edit_Box(view, x(), y(), width(), height());
  }

  // Draws `text`, with the cursor after it while the field has the focus.
  // Called after DrawBox().
  virtual void DrawText(PixelView& view, const char* text) {
    Skin::Draw_Edit_Text(view, text, x(), y(), width(), Color, TextFont,
                         TextFlags, HasFocus(), MaxLength);
  }

  // Applies one typed character: '\r' drops the focus, '\b' deletes the last
  // character, and anything else is appended if the style, MaxLength and the
  // box's width allow it. Returns false for '\r', so Action() lets the field's
  // ID be reported, and true for everything else, used or not, so the key is
  // consumed.
  virtual bool TypeCharacter(char character) {
    // Measured from the buffer each time: a drop list or the dialog may have
    // rewritten it since the last key, even while the field has the focus.
    const int length = static_cast<int>(std::string_view(String.data()).size());
    switch (character) {
      // Return and Backspace come here even when they type no character;
      // nothing to do then, but the key is still consumed.
      case 0:
        break;

      // Return false so the field's ID is reported to the dialog.
      case '\r':
        ClearFocus();
        return false;

      case '\b':
        if (length > 0) {
          base::At(String, base::ToSize(length - 1)) = '\0';
          FlagToRedraw();
        }
        break;

      default: {
        // The box keeps a pixel of border on each side free.
        const FontStyle font = Skin::FontStyleFor(TextFont, TextFlags);
        if (StringPixelWidth(font, String.data()) +
                CharPixelWidth(font, character) >=
            width() - 2) {
          break;
        }
        if (length >= MaxLength) {
          break;
        }

        // Reject non-printable characters, and a leading space, which would
        // make the text look empty.
        if (!isgraph(character) && character != ' ') {
          break;
        }
        if (character == ' ' && length == 0) {
          break;
        }

        if (style_.uppercase && isalpha(character) != 0) {
          character = static_cast<char>(toupper(character));
        }

        // Reject characters no enabled EditStyle category accepts. A space
        // gets through whatever the style.
        const bool accepted = (style_.numeric && isdigit(character) != 0) ||
                              (style_.alpha && isalpha(character) != 0) ||
                              (style_.misc && isalnum(character) == 0) ||
                              character == ' ';
        if (!accepted) {
          break;
        }

        // Ask for the redraw by hand: Action() clears the keyboard flag so no
        // ID is reported for the keystroke, and with no event left
        // Gadget::Action() flags nothing.
        base::At(String, base::ToSize(length)) = character;
        base::At(String, base::ToSize(length + 1)) = '\0';
        FlagToRedraw();
        break;
      }
    }
    return true;
  }

 private:
  // Returns the first `capacity` bytes of `buffer`, the last of them made
  // '\0'. Throws std::invalid_argument if nothing would be left.
  static std::span<char> PrepareEditBuffer(
      // Clang 23 cannot trace the buffer through std::span::first().
      // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
      std::span<char> buffer ABSL_ATTRIBUTE_LIFETIME_BOUND, int capacity) {
    if (buffer.empty() || capacity <= 0) {
      throw std::invalid_argument("empty edit buffer");
    }
    const std::span<char> used =
        buffer.first(std::min(buffer.size(), static_cast<size_t>(capacity)));
    used.back() = '\0';
    return used;
  }

  bool read_only_ = false;  // set_read_only(); Action() then ignores all input.
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_EDIT_H_
