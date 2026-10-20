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

// EditClass, the one-line text field of the dialogs and the scenario editor,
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

// Which typed characters an EditClass accepts. A space is accepted whatever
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
// Get_Text()) when the dialog ends.
//
// Example:
//   char name[12] = "";
//   EditClass name_edit(kNameId, name, sizeof(name), font, flags,
//                       base::Point{x, y}, width, -1, EditClass::kAlpha);
//   buttons.Add(name_edit);
// NOLINTBEGIN(portability-template-virtual-member-function): see WidgetSkin.
template <WidgetSkin Skin>
class EditClass : public Control {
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
  // `position`, editing `text` in place. Only the first `max_len` bytes of
  // `text` are used, the null terminator included; the last of them is set to
  // '\0', cutting the text short if it was longer. A `h` of -1 is the
  // font's height plus the skin's padding; a `w` of -1 fits the starting text,
  // or `max_len` - 1 wide characters when it is empty. Throws
  // std::invalid_argument if `text` is empty or `max_len` is not positive.
  EditClass(int id, std::span<char> text ABSL_ATTRIBUTE_LIFETIME_BOUND,
            int max_len, Skin::Font font, Skin::PrintFlags flags,
            base::Point position, int w = -1, int h = -1,
            EditStyle style = kAlphanumeric)
      : Control(id, base::Rect{position.x(), position.y(), w, h},
                InputFlags::kLeftPress),
        TextFont(font),
        TextFlags(Skin::Edit_Flags(flags)),
        EditFlags(style),
        String(text),
        MaxLength(std::min(max_len, static_cast<int>(text.size())) - 1),
        Color(Skin::Edit_Default_Color()) {
    PrepareEditBuffer(String, max_len);
    Length = static_cast<int>(std::string_view(String.data()).size());
    Gadget::FlagToRedraw();

    if (w == -1 || h == -1) {
      const FontStyle font_style = Skin::FontStyleFor(TextFont, TextFlags);
      if (h == -1) {
        set_height(FontMaxHeight(font_style) + Skin::kEditHeightPad);
      }
      if (w == -1) {
        if (!std::string_view(String.data()).empty()) {
          set_width(StringPixelWidth(font_style, String.data()) + 6);
        } else {
          // Room for one 'X' more than MaxLength, so ordinary text reaches
          // MaxLength before Handle_Key()'s width check stops it.
          // CharPixelWidth() already includes the spacing, so it is counted
          // twice here, as it always was.
          set_width(((CharPixelWidth(font_style, 'X') + font_style.x_spacing) *
                     (MaxLength + 1)) +
                    2);
        }
      }
    }
  }
  ~EditClass() override = default;
  EditClass(const EditClass&) = delete;
  EditClass& operator=(const EditClass&) = delete;
  EditClass(EditClass&&) = delete;
  EditClass& operator=(EditClass&&) = delete;

  // Takes the focus, re-reading the length of the text: the caller may have
  // rewritten the buffer since the field last had it.
  void SetFocus() override {
    Length = 0;
    if (!String.empty()) {
      Length = static_cast<int>(std::string_view(String.data()).size());
    }
    Control::SetFocus();
  }

  // Edits `text` from now on, as the constructor does: only its first
  // `max_len` bytes are used, the last of them set to '\0'. Does not copy;
  // `text` must outlive this field. The field keeps its size.
  virtual void Set_Text(std::span<char> text, int max_len) {
    String = text;
    PrepareEditBuffer(String, max_len);
    MaxLength = static_cast<int>(String.size()) - 1;
    Length = static_cast<int>(std::string_view(String.data()).size());
    FlagToRedraw();
  }
  // The buffer being edited, cut to the bytes the field uses, and its text.
  std::span<char> Get_Text_Buffer() { return String; }
  virtual char* Get_Text() { return String.data(); }
  // Draws the text in `color` from now on.
  void Set_Color(Skin::TextColor color) { Color = color; }

  // A read-only field ignores every click and key, and so never takes the
  // focus; it still draws its text.
  void Set_Read_Only(bool rdonly) { IsReadOnly = rdonly; }
  // The most characters the text can hold, the terminator not counted.
  [[nodiscard]] int Get_Max_Length() const { return MaxLength; }

 protected:
  // Draws through Draw_Background() and Draw_Text(), which the subclasses
  // override.
  void Draw(PixelView& view) override {
    Draw_Background(view);
    Draw_Text(view, String.data());
  }

  Skin::Font TextFont;         // The font the text renders in.
  Skin::PrintFlags TextFlags;  // Text rendering style (alignment, colour).
  EditStyle EditFlags{};       // The characters typing may add.

  // The caller's buffer, cut to the bytes the field uses; its last byte is
  // always '\0'.
  std::span<char> String;
  int MaxLength;  // String.size() - 1: the most characters the text holds.
  // The text's length, kept by Handle_Key() and re-read by SetFocus(). Always
  // <= MaxLength.
  // TODO: Goes stale when the buffer is rewritten while the field has the
  // focus (a DropListClass copying the picked item into it); the next
  // character typed then lands at the old length, past the new terminator or
  // in the middle of the new text.
  int Length{};

  Skin::TextColor Color;  // Colour the text is drawn in.

  // A left press takes the focus and reports no ID. A key while focused goes
  // to Handle_Key(); the keys it uses are consumed (`key` becomes KN_NONE),
  // and Return is left for Control::Action() to report as ButtonKey(id()).
  // Esc drops the focus and leaves `key` for the dialog.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override {
    using engine::window::KN_BACKSPACE;
    using engine::window::KN_ESC;
    using engine::window::KN_NONE;
    using engine::window::KN_RETURN;
    if (IsReadOnly) {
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
        const auto ascii = TheKeyboard().TypedCharacter(key);

        // Only printable characters, Return and Backspace go to Handle_Key();
        // other keys (arrows, function keys, Tab) and characters past 127,
        // which are negative in a char, are swallowed.
        if (ascii >= ' ' || key == KN_RETURN || key == KN_BACKSPACE) {
          // GadgetList sets kKeyboard only on events with no mouse bits, so
          // the release test is always true here.
          if ((!base::Any(flags & InputFlags::kLeftRelease) &&
               !base::Any(flags & InputFlags::kRightRelease)) &&
              Handle_Key(ascii)) {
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
  virtual void Draw_Background(PixelView& view) {
    Skin::Draw_Edit_Box(view, x(), y(), width(), height());
  }

  // Draws `text`, with the cursor after it while the field has the focus.
  // Called after Draw_Background().
  virtual void Draw_Text(PixelView& view, const char* text) {
    Skin::Draw_Edit_Text(view, text, x(), y(), width(), Color, TextFont,
                         TextFlags, HasFocus(), MaxLength);
  }

  // Applies one typed character: '\r' drops the focus, '\b' deletes the last
  // character, and anything else is appended if the style, MaxLength and the
  // box's width allow it. Returns false for '\r', so Action() lets the field's
  // ID be reported, and true for everything else, used or not, so the key is
  // consumed.
  virtual bool Handle_Key(char ascii) {
    switch (ascii) {
      // Return and Backspace come here even when they type no character;
      // nothing to do then, but the key is still consumed.
      case 0:
        break;

      // Return false so the field's ID is reported to the dialog.
      case '\r':
        ClearFocus();
        return false;

      case '\b':
        if (Length) {
          Length--;
          base::At(String, base::ToSize(Length)) = '\0';
          FlagToRedraw();
        }
        break;

      default: {
        // The box keeps a pixel of border on each side free.
        const FontStyle font = Skin::FontStyleFor(TextFont, TextFlags);
        if (StringPixelWidth(font, String.data()) +
                CharPixelWidth(font, ascii) >=
            width() - 2) {
          break;
        }
        if (Length >= MaxLength) {
          break;
        }

        // Reject non-printable characters, and a leading space, which would
        // make the text look empty.
        if (!isgraph(ascii) && ascii != ' ') {
          break;
        }
        if (ascii == ' ' && Length == 0) {
          break;
        }

        if (EditFlags.uppercase && isalpha(ascii) != 0) {
          ascii = static_cast<char>(toupper(ascii));
        }

        // Reject characters no enabled EditStyle category accepts. A space
        // gets through whatever the style.
        const bool accepted = (EditFlags.numeric && isdigit(ascii) != 0) ||
                              (EditFlags.alpha && isalpha(ascii) != 0) ||
                              (EditFlags.misc && isalnum(ascii) == 0) ||
                              ascii == ' ';
        if (!accepted) {
          break;
        }

        // Ask for the redraw by hand: Action() clears the keyboard flag so no
        // ID is reported for the keystroke, and with no event left
        // Gadget::Action() flags nothing.
        base::At(String, base::ToSize(Length++)) = ascii;
        base::At(String, base::ToSize(Length)) = '\0';
        FlagToRedraw();
        break;
      }
    }
    return true;
  }

 private:
  // Narrows `buffer` to its first `capacity` bytes and makes the last of them
  // '\0'. Throws std::invalid_argument if nothing would be left.
  static void PrepareEditBuffer(std::span<char>& buffer, int capacity) {
    if (buffer.empty() || capacity <= 0) {
      throw std::invalid_argument("empty edit buffer");
    }
    buffer =
        buffer.first(std::min(buffer.size(), static_cast<size_t>(capacity)));
    buffer.back() = '\0';
  }

  bool IsReadOnly = false;  // Set_Read_Only(); Action() then ignores all input.
};
// NOLINTEND(portability-template-virtual-member-function)

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_EDIT_H_
