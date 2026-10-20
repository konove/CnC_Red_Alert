// Tests for EditField: the font it measures its text with, and typing into
// a buffer rewritten while the field has the focus.

#include "game/ui/edit.h"

#include <cstddef>
#include <span>

#include "base/point.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "gtest/gtest.h"

namespace game {

// Records the font and flags an edit field measures its text with, and
// strips flag 1 in Edit_Flags() the way Red Alert's skin strips TPF_CENTER.
// Draws nothing.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the WidgetSkin concept names, as never emitted.
struct FontRecordingSkin {
  using TextColor = int;
  using Font = int;
  using PrintFlags = int;
  static constexpr int kEditHeightPad = 1;
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline Font last_font = -1;
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline PrintFlags last_flags = -1;
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static PrintFlags Edit_Flags(const PrintFlags flags) { return flags / 2 * 2; }
  static FontStyle FontStyleFor(const Font font, const PrintFlags flags) {
    last_font = font;
    last_flags = flags;
    return {};
  }
  static TextColor Edit_Default_Color() { return 0; }
  static void Draw_Edit_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                            int /*w*/, int /*h*/) {}
  static void Draw_Edit_Text(PixelView& /*view*/, const char* /*text*/,
                             int /*x*/, int /*y*/, int /*w*/,
                             TextColor /*color*/, Font /*font*/,
                             PrintFlags /*f*/, bool /*focused*/,
                             int /*max_length*/) {}
};

namespace {

// Exposes the key handling Action() hands typed characters to.
class TypingEdit : public EditField<FontRecordingSkin> {
 public:
  using EditField::EditField;
  using EditField::TypeCharacter;
};

// A drop list copies the picked item into the buffer while the field may
// have the focus; typing afterwards appends to what the buffer now holds.
TEST(EditFieldTest, TypingAppendsToTextRewrittenWhileFocused) {
  char text[8] = "abc";
  TypingEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 10);
  edit.SetFocus();
  base::SafeCopy(text, "z");
  edit.TypeCharacter('x');
  EXPECT_STREQ(text, "zx");
}

TEST(EditFieldTest, TypingAppendsToLongerTextRewrittenWhileFocused) {
  char text[8] = "a";
  TypingEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 10);
  edit.SetFocus();
  base::SafeCopy(text, "long");
  edit.TypeCharacter('x');
  EXPECT_STREQ(text, "longx");
}

TEST(EditFieldTest, EditFieldKeepsItsFontThroughEditFlags) {
  char text[8] = "abc";
  const EditField<FontRecordingSkin> edit(1, text, sizeof(text), /*font=*/7,
                                          /*flags=*/3, base::Point{0, 0},
                                          /*width=*/100);
  EXPECT_EQ(FontRecordingSkin::last_font, 7);
  EXPECT_EQ(FontRecordingSkin::last_flags, 2);
}

}  // namespace
}  // namespace game
