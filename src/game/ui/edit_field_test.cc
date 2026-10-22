// Tests for EditField: how it takes over the caller's buffer, which keys and
// clicks change the text or the focus and what they report, which characters
// each style accepts, and what it asks the skin to draw.

#include "game/ui/edit_field.h"

#include <cstddef>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {

// Records the font and flags an edit field measures its text with, and what
// it was last asked to draw; strips flag 1 in Edit_Flags() the way Red Alert's
// skin strips TPF_CENTER. Its fonts have no glyphs, so every text is 0 pixels
// wide and FontMaxHeight() is 0. Draws nothing.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the StaticWidgetSkin concept names, as never
// emitted.
struct EditTestSkin {
  using TextColor = int;
  using Font = int;
  using PrintFlags = int;
  static constexpr int kEditHeightPad = 1;
  // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
  static inline Font last_font = -1;
  static inline PrintFlags last_flags = -1;
  static inline base::Rect drawn_box{};
  static inline std::string drawn_text;
  static inline TextColor drawn_color = -1;
  static inline bool drawn_focused = false;
  static inline int drawn_max_length = -1;
  // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static PrintFlags Edit_Flags(const PrintFlags flags) { return flags / 2 * 2; }
  static FontStyle Font_Style_For(const Font font, const PrintFlags flags) {
    last_font = font;
    last_flags = flags;
    return {};
  }
  static TextColor Edit_Default_Color() { return 4; }
  static void Draw_Edit_Box(PixelView& /*view*/, const int x, const int y,
                            const int width, const int height) {
    drawn_box = base::Rect{x, y, width, height};
  }
  static void Draw_Edit_Text(PixelView& /*view*/, const std::string_view text,
                             const int /*x*/, const int /*y*/,
                             const int /*width*/, const TextColor color,
                             const Font /*font*/, const PrintFlags /*flags*/,
                             const bool focused, const int max_length) {
    drawn_text = text;
    drawn_color = color;
    drawn_focused = focused;
    drawn_max_length = max_length;
  }
};

namespace {

using engine::window::KeyNumber;
using engine::window::KN_1;
using engine::window::KN_A;
using engine::window::KN_BACKSPACE;
using engine::window::KN_ESC;
using engine::window::KN_LEFT;
using engine::window::KN_NONE;
using engine::window::KN_RETURN;
using engine::window::KN_TAB;
using InputFlags = Gadget::InputFlags;

constexpr int kId = 3;

// Exposes Action(), which Gadget::Input() calls, the key handling Action()
// hands typed characters to, and what the subclasses read.
class TestEdit : public EditField<EditTestSkin> {
 public:
  using EditField::Action;
  using EditField::color;
  using EditField::EditField;
  using EditField::font;
  using EditField::print_flags;
  using EditField::TypeCharacter;
};

class EditFieldTest : public testing::Test {
 protected:
  // Reads a keystroke of `key` that typed `character` from the keyboard, as
  // GadgetList does before it offers the key, so that TypedCharacter() finds
  // it. With no SDL keyboard the key number alone types nothing.
  void ReadKey(const KeyNumber key, const char character) {
    input_.keyboard().Put(
        engine::window::InputEvent{.key = key, .character = character});
    input_.keyboard().Read();
  }

  // Feeds that keystroke to the field and returns the key it leaves.
  KeyNumber Press(TestEdit& edit, const KeyNumber key,
                  const char character = '\0') {
    ReadKey(key, character);
    KeyNumber result = key;
    edit.Action(InputFlags::kKeyboard, result, base::Point{});
    return result;
  }

  // Types each of `characters` into `edit`, focused first.
  void Type(TestEdit& edit, const std::string_view characters) {
    edit.SetFocus();
    for (const char character : characters) {
      Press(edit, KN_A, character);
    }
  }

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelView view_;
  char text_[8] = "ab";
  TestEdit edit_{kId,           text_,
                 sizeof(text_), /*font=*/7,
                 /*flags=*/3,   base::Point{10, 20},
                 /*width=*/100,
                 /*height=*/9};
};

TEST_F(EditFieldTest, KeepsItsFontAndTheSkinsEditFlags) {
  EXPECT_EQ(edit_.font(), 7);
  EXPECT_EQ(edit_.print_flags(), 2);
  EXPECT_EQ(edit_.color(), 4);
}

TEST_F(EditFieldTest, MeasuresItsHeightWithItsFontWhenNoneIsGiven) {
  char text[8] = "abc";
  const TestEdit edit(1, text, sizeof(text), /*font=*/7, /*flags=*/3,
                      base::Point{0, 0}, /*width=*/100);
  EXPECT_EQ(EditTestSkin::last_font, 7);
  EXPECT_EQ(EditTestSkin::last_flags, 2);
  // FontMaxHeight() of a font with no glyphs, plus the skin's padding.
  EXPECT_EQ(edit.height(), 1);
  EXPECT_EQ(edit_.height(), 9);
}

TEST_F(EditFieldTest, UsesOnlyCapacityBytesOfTheBufferAndTerminatesThem) {
  char text[8] = "abcdef";
  const TestEdit edit(1, text, /*capacity=*/4, 0, 0, base::Point{0, 0}, 100);
  EXPECT_EQ(edit.text(), "abc");
  EXPECT_EQ(edit.max_length(), 3);
  EXPECT_EQ(edit.buffer().size(), 4U);
  EXPECT_EQ(edit.buffer().data(), text);
}

TEST_F(EditFieldTest, ACapacityPastTheBufferIsCutToTheBuffer) {
  char text[4] = "abc";
  const TestEdit edit(1, text, /*capacity=*/50, 0, 0, base::Point{0, 0}, 100);
  EXPECT_EQ(edit.max_length(), 3);
  EXPECT_EQ(edit.text(), "abc");
}

TEST_F(EditFieldTest, RefusesAnEmptyBufferOrNoCapacity) {
  char text[4] = "abc";
  EXPECT_THROW(TestEdit(1, std::span<char>{}, 4, 0, 0, base::Point{0, 0}, 100),
               std::invalid_argument);
  EXPECT_THROW(TestEdit(1, text, 0, 0, 0, base::Point{0, 0}, 100),
               std::invalid_argument);
  EXPECT_THROW(edit_.SetBuffer(text, 0), std::invalid_argument);
}

TEST_F(EditFieldTest, SetBufferEditsTheNewBufferAndRedraws) {
  edit_.DrawIfNeeded(view_);
  char other[6] = "hello";
  edit_.SetBuffer(other, /*capacity=*/3);
  EXPECT_EQ(edit_.text(), "he");
  EXPECT_EQ(edit_.max_length(), 2);
  EXPECT_TRUE(edit_.DrawIfNeeded(view_));
  EXPECT_EQ(EditTestSkin::drawn_text, "he");
}

TEST_F(EditFieldTest, DrawsItsBoxAndTextWithTheFocusAndMaxLength) {
  edit_.set_color(9);
  edit_.SetFocus();
  edit_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(EditTestSkin::drawn_box, (base::Rect{10, 20, 100, 9}));
  EXPECT_EQ(EditTestSkin::drawn_text, "ab");
  EXPECT_EQ(EditTestSkin::drawn_color, 9);
  EXPECT_TRUE(EditTestSkin::drawn_focused);
  EXPECT_EQ(EditTestSkin::drawn_max_length, 7);
}

TEST_F(EditFieldTest, ALeftPressTakesTheFocusAndReportsNothing) {
  edit_.DrawIfNeeded(view_);
  KeyNumber key = KN_NONE;
  EXPECT_FALSE(edit_.Action(InputFlags::kLeftPress, key, base::Point{}));
  EXPECT_TRUE(edit_.HasFocus());
  EXPECT_EQ(key, KN_NONE);
  EXPECT_TRUE(edit_.DrawIfNeeded(view_));
}

TEST_F(EditFieldTest, AReadOnlyFieldIgnoresClicksAndKeys) {
  edit_.set_read_only(true);
  KeyNumber key = KN_NONE;
  EXPECT_FALSE(edit_.Action(InputFlags::kLeftPress, key, base::Point{}));
  EXPECT_FALSE(edit_.HasFocus());

  edit_.SetFocus();
  EXPECT_EQ(Press(edit_, KN_A, 'a'), KN_A);
  EXPECT_EQ(edit_.text(), "ab");
}

TEST_F(EditFieldTest, TypedCharactersAreAppendedAndConsumed) {
  edit_.SetFocus();
  EXPECT_EQ(Press(edit_, KN_A, 'a'), KN_NONE);
  EXPECT_EQ(Press(edit_, KN_1, '1'), KN_NONE);
  EXPECT_EQ(edit_.text(), "aba1");
}

TEST_F(EditFieldTest, KeysThatTypeNothingAreSwallowed) {
  edit_.SetFocus();
  EXPECT_EQ(Press(edit_, KN_TAB), KN_NONE);
  EXPECT_EQ(Press(edit_, KN_LEFT), KN_NONE);
  EXPECT_EQ(edit_.text(), "ab");
  EXPECT_TRUE(edit_.HasFocus());
}

TEST_F(EditFieldTest, ReturnDropsTheFocusAndReportsTheField) {
  edit_.SetFocus();
  ReadKey(KN_RETURN, '\r');
  KeyNumber key = KN_RETURN;
  EXPECT_TRUE(edit_.Action(InputFlags::kKeyboard, key, base::Point{}));
  EXPECT_EQ(key, engine::window::ButtonKey(kId));
  EXPECT_FALSE(edit_.HasFocus());
  EXPECT_EQ(edit_.text(), "ab");
}

TEST_F(EditFieldTest, EscDropsTheFocusAndLeavesTheKeyForTheDialog) {
  edit_.SetFocus();
  KeyNumber key = KN_ESC;
  EXPECT_FALSE(edit_.Action(InputFlags::kKeyboard, key, base::Point{}));
  EXPECT_EQ(key, KN_ESC);
  EXPECT_FALSE(edit_.HasFocus());
  EXPECT_EQ(edit_.text(), "ab");
}

TEST_F(EditFieldTest, BackspaceDeletesTheLastCharacterUntilNoneAreLeft) {
  edit_.SetFocus();
  EXPECT_EQ(Press(edit_, KN_BACKSPACE, '\b'), KN_NONE);
  EXPECT_EQ(edit_.text(), "a");
  EXPECT_EQ(Press(edit_, KN_BACKSPACE, '\b'), KN_NONE);
  EXPECT_EQ(edit_.text(), "");
  EXPECT_EQ(Press(edit_, KN_BACKSPACE, '\b'), KN_NONE);
  EXPECT_EQ(edit_.text(), "");
}

TEST_F(EditFieldTest, StopsAtTheMaxLength) {
  Type(edit_, "aaaaaaa");
  EXPECT_EQ(edit_.text(), "abaaaaa");
  EXPECT_EQ(text_[7], '\0');
}

TEST_F(EditFieldTest, StopsWhenAnotherCharacterWouldNotFitTheBox) {
  // The box keeps a pixel free on each side, so a box 2 wide has no room
  // even for this skin's 0-pixel characters.
  char text[8] = "";
  TestEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, /*width=*/2);
  Type(edit, "a");
  EXPECT_EQ(edit.text(), "");
}

TEST_F(EditFieldTest, ASpaceIsAcceptedInAnyStyleButNotFirst) {
  char text[8] = "";
  TestEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 9,
                TestEdit::kNumeric);
  Type(edit, " 1 1");
  EXPECT_EQ(edit.text(), "1 1");
}

TEST_F(EditFieldTest, NumericFieldsTakeOnlyDigits) {
  char text[8] = "";
  TestEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 9,
                TestEdit::kNumeric);
  Type(edit, "a,1");
  EXPECT_EQ(edit.text(), "1");
}

TEST_F(EditFieldTest, AlphaFieldsTakeOnlyLetters) {
  char text[8] = "";
  TestEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 9,
                TestEdit::kAlpha);
  Type(edit, "1,a");
  EXPECT_EQ(edit.text(), "a");
}

TEST_F(EditFieldTest, AlphanumericFieldsAlsoTakePunctuation) {
  char text[8] = "";
  TestEdit edit(1, text, sizeof(text), 0, 0, base::Point{0, 0}, 100, 9,
                TestEdit::kAlphanumeric);
  Type(edit, "a,1");
  EXPECT_EQ(edit.text(), "a,1");
}

TEST_F(EditFieldTest, NonPrintableCharactersAreRefused) {
  edit_.SetFocus();
  EXPECT_TRUE(edit_.TypeCharacter('\x7f'));
  EXPECT_TRUE(edit_.TypeCharacter('\0'));
  EXPECT_EQ(edit_.text(), "ab");
}

// A drop list copies the picked item into the buffer while the field may
// have the focus; typing afterwards appends to what the buffer now holds.
TEST_F(EditFieldTest, TypingAppendsToTextRewrittenWhileFocused) {
  edit_.SetFocus();
  base::SafeCopy(text_, "z");
  edit_.TypeCharacter('x');
  EXPECT_EQ(edit_.text(), "zx");
}

TEST_F(EditFieldTest, TypingAppendsToLongerTextRewrittenWhileFocused) {
  edit_.SetFocus();
  base::SafeCopy(text_, "long");
  edit_.TypeCharacter('x');
  EXPECT_EQ(edit_.text(), "longx");
}

}  // namespace
}  // namespace game
