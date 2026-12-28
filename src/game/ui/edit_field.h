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

#ifndef CNC_RED_ALERT_GAME_UI_EDIT_FIELD_H_
#define CNC_RED_ALERT_GAME_UI_EDIT_FIELD_H_

#include <span>
#include <string_view>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/font_id.h"
#include "game/ui/input.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

// Which typed characters an EditField accepts. A space is accepted whatever
// the style, except as the first character.
struct EditStyle {
  bool alpha;      // Accept letters.
  bool numeric;    // Accept digits.
  bool misc;       // Accept printable characters that are neither.
};

// A one-line text field. A click gives it the focus; while it has the focus
// the keys typed edit its text, Backspace deletes the last character, Return
// drops the focus and reports ButtonKey(id()), and Esc drops the focus and
// passes the Esc key on. Characters can only be added at the end, and only
// while they fit in the buffer and inside the box. It draws through its
// skin's DrawEditBox() and DrawEditText().
//
// The field does not own its text: it edits the caller's null-terminated
// buffer in place, and the caller reads the result from that buffer (or
// text()) when the dialog ends.
//
// Example:
//   char name[12] = "";
//   EditField name_edit(kUiSkin, kNameId, name, sizeof(name), font, flags,
//                       base::Point{x, y}, width, -1, EditField::kAlpha);
//   buttons.Add(name_edit);
class EditField : public Control {
 public:
  using EditStyle = game::EditStyle;

  static constexpr EditStyle kAlphanumeric{
      .alpha = true,
      .numeric = true,
      .misc = true,
  };
  static constexpr EditStyle kNumeric{
      .alpha = false,
      .numeric = true,
      .misc = false,
  };
  static constexpr EditStyle kAlpha{
      .alpha = true,
      .numeric = false,
      .misc = false,
  };

  // A field drawn by `skin`, which must outlive it, reported as
  // ButtonKey(`id`), with its top-left corner at `position`, editing `text`
  // in place. Only the first `capacity` bytes of `text` are used, the null
  // terminator included; the last of them is set to '\0', cutting the text
  // short if it was longer. A `height` of -1 is the font's height plus the
  // skin's padding. Throws std::invalid_argument if `text` is empty or
  // `capacity` is not positive.
  EditField(const WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND, int id,
            std::span<char> text ABSL_ATTRIBUTE_LIFETIME_BOUND, int capacity,
            FontId font, TextPrintType flags, base::Point position, int width,
            int height = -1, EditStyle style = kAlphanumeric);
  EditField(const EditField&) = delete;
  EditField& operator=(const EditField&) = delete;
  EditField(EditField&&) = delete;
  EditField& operator=(EditField&&) = delete;
  ~EditField() override = default;

  // Edits `buffer` from now on, as the constructor does with its text: only
  // its first `capacity` bytes are used, the last of them set to '\0'. Does
  // not copy; `buffer` must outlive this field. The field keeps its size.
  void SetBuffer(std::span<char> buffer, int capacity);
  // The buffer being edited, cut to the bytes the field uses, and its text.
  [[nodiscard]] std::span<char> buffer() const { return buffer_; }
  [[nodiscard]] std::string_view text() const { return buffer_.data(); }
  // Draws the text in `color` from now on.
  void set_color(const TextColor color) { color_ = color; }

  // A read-only field ignores every click and key, and so never takes the
  // focus; it still draws its text.
  void set_read_only(const bool read_only) { read_only_ = read_only; }
  // The most characters the text can hold, the terminator not counted.
  [[nodiscard]] int max_length() const {
    return static_cast<int>(buffer_.size()) - 1;
  }

 protected:
  // Draws the box, then the text through DrawFieldText(), which the subclasses
  // override.
  void Draw(PixelView& view) override;

  // The font, print flags and colour the text is drawn in.
  [[nodiscard]] FontId font() const { return font_; }
  [[nodiscard]] TextPrintType print_flags() const { return print_flags_; }
  [[nodiscard]] TextColor color() const { return color_; }

  // The skin that draws the field and measures its text.
  [[nodiscard]] const WidgetSkin& skin() const { return *skin_; }

  // A left press takes the focus and reports no ID. A key while focused goes
  // to TypeCharacter(); the keys it uses are consumed (`key` becomes KN_NONE),
  // and Return is left for Control::Action() to report as ButtonKey(id()).
  // Esc drops the focus and leaves `key` for the dialog.
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;

  // Draws the box behind the text.
  void DrawBox(PixelView& view);

  // Draws `text`, with the cursor after it while the field has the focus.
  // Called after DrawBox(). Not named DrawText(): <windows.h> defines that as a
  // macro, which would rename the function in the files that include it.
  virtual void DrawFieldText(PixelView& view, const char* text);

  // Applies one typed character: Return drops the focus, Backspace deletes
  // the last character, and anything else is appended if the style,
  // max_length() and the box's width allow it. Returns false for Return, so
  // Action() lets the field's ID be reported, and true for everything else,
  // used or not, so the key is consumed.
  bool TypeCharacter(char character);

 private:
  // Whether `character` is printable and in a category style_ enables.
  [[nodiscard]] bool StyleAccepts(char character) const;

  // Cuts buffer_ to its first `capacity` bytes and makes the last of them
  // '\0'. Throws std::invalid_argument if nothing would be left.
  void TrimBuffer(int capacity);

  const WidgetSkin* skin_;     // Never null.
  FontId font_;                // The font the text renders in.
  TextPrintType print_flags_;  // Alignment and style of the text.
  EditStyle style_;            // The characters typing may add.

  // The caller's buffer, cut to the bytes the field uses; its last byte is
  // always '\0'.
  std::span<char> buffer_;

  TextColor color_;  // Colour the text is drawn in.

  bool read_only_ = false;  // set_read_only(); Action() then ignores all input.
};

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_EDIT_FIELD_H_
