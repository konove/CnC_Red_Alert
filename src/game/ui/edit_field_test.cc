// Tests for EditField: how it takes over the caller's buffer, which keys and
// clicks change the text or the focus and what they report, which characters
// each style accepts, and what it asks the skin to draw.

#include "game/ui/edit_field.h"

#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "gtest/gtest.h"

namespace game {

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

// The default colour of FakeWidgetSkin's edit fields, and another.
const TextColor kDefaultColor = engine::gfx::PaletteIndex{4};
const TextColor kOtherColor = engine::gfx::PaletteIndex{9};

// TPF_CENTER and TPF_RIGHT: the first is dropped by FakeWidgetSkin's
// EditFlags(), the second kept.
constexpr TextPrintType kFlags =
    TextPrintType::TPF_CENTER | TextPrintType::TPF_RIGHT;
constexpr TextPrintType kKeptFlags = TextPrintType::TPF_RIGHT;
constexpr FontId kFont = FakeFont::kLarge;

// Exposes Action(), which Gadget::Input() calls, the key handling Action()
// hands typed characters to, and what the subclasses read.
class TestEdit : public EditField {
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
  FakeWidgetSkin skin_;
  TestEdit edit_{skin_,
                 kId,
                 text_,
                 sizeof(text_),
                 kFont,
                 kFlags,
                 base::Point{10, 20},
                 /*width=*/100,
                 /*height=*/9};
};

TEST_F(EditFieldTest, KeepsItsFontAndTheSkinsEditFlags) {
  EXPECT_EQ(edit_.font(), kFont);
  EXPECT_EQ(edit_.print_flags(), kKeptFlags);
  EXPECT_EQ(edit_.color(), kDefaultColor);
  ASSERT_EQ(skin_.edit_flags_calls.size(), 1U);
  EXPECT_EQ(skin_.edit_flags_calls.back(), kFlags);
}

TEST_F(EditFieldTest, MeasuresItsHeightWithItsFontWhenNoneIsGiven) {
  char text[8] = "abc";
  const TestEdit edit(skin_, 1, text, sizeof(text), kFont, kFlags,
                      base::Point{0, 0}, /*width=*/100);
  ASSERT_FALSE(skin_.font_style_calls.empty());
  EXPECT_EQ(skin_.font_style_calls.back().font, kFont);
  EXPECT_EQ(skin_.font_style_calls.back().flags, kKeptFlags);
  // FontMaxHeight() of a font with no glyphs, plus the skin's padding.
  EXPECT_EQ(edit.height(), 1);
  EXPECT_EQ(edit_.height(), 9);
}

// Tiberian Dawn pads its edit fields 2 pixels to Red Alert's 1.
TEST_F(EditFieldTest, TheSkinsHeightPadSetsTheDefaultHeight) {
  char text[8] = "abc";
  const FakeWidgetSkin padded({.gauge_thumb_pixels = 4,
                               .edit_height_pad = 2,
                               .list_out_of_range_selects_first = true});
  const TestEdit tall(padded, 1, text, sizeof(text), kFont, kFlags,
                      base::Point{0, 0}, /*width=*/100);
  const TestEdit normal(skin_, 1, text, sizeof(text), kFont, kFlags,
                        base::Point{0, 0}, /*width=*/100);
  EXPECT_EQ(tall.height(), normal.height() + 1);
}

TEST_F(EditFieldTest, UsesOnlyCapacityBytesOfTheBufferAndTerminatesThem) {
  char text[8] = "abcdef";
  const TestEdit edit(skin_, 1, text, /*capacity=*/4, kFont, kKeptFlags,
                      base::Point{0, 0}, 100);
  EXPECT_EQ(edit.text(), "abc");
  EXPECT_EQ(edit.max_length(), 3);
  EXPECT_EQ(edit.buffer().size(), 4U);
  EXPECT_EQ(edit.buffer().data(), text);
}

TEST_F(EditFieldTest, ACapacityPastTheBufferIsCutToTheBuffer) {
  char text[4] = "abc";
  const TestEdit edit(skin_, 1, text, /*capacity=*/50, kFont, kKeptFlags,
                      base::Point{0, 0}, 100);
  EXPECT_EQ(edit.max_length(), 3);
  EXPECT_EQ(edit.text(), "abc");
}

TEST_F(EditFieldTest, RefusesAnEmptyBufferOrNoCapacity) {
  char text[4] = "abc";
  EXPECT_THROW(TestEdit(skin_, 1, std::span<char>{}, 4, kFont, kKeptFlags,
                        base::Point{0, 0}, 100),
               std::invalid_argument);
  EXPECT_THROW(
      TestEdit(skin_, 1, text, 0, kFont, kKeptFlags, base::Point{0, 0}, 100),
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
  ASSERT_FALSE(skin_.edit_text_calls.empty());
  EXPECT_EQ(skin_.edit_text_calls.back().text, "he");
}

TEST_F(EditFieldTest, DrawsItsBoxAndTextWithTheFocusAndMaxLength) {
  edit_.set_color(kOtherColor);
  edit_.SetFocus();
  edit_.DrawIfNeeded(view_, /*forced=*/true);
  ASSERT_EQ(skin_.edit_box_calls.size(), 1U);
  EXPECT_EQ(skin_.edit_box_calls.back(), (base::Rect{10, 20, 100, 9}));
  ASSERT_EQ(skin_.edit_text_calls.size(), 1U);
  const FakeWidgetSkin::EditTextCall& drawn = skin_.edit_text_calls.back();
  EXPECT_EQ(drawn.text, "ab");
  EXPECT_EQ(drawn.at, (base::Point{10, 20}));
  EXPECT_EQ(drawn.width, 100);
  EXPECT_EQ(drawn.color, kOtherColor);
  EXPECT_EQ(drawn.font, kFont);
  EXPECT_EQ(drawn.flags, kKeptFlags);
  EXPECT_TRUE(drawn.focused);
  EXPECT_EQ(drawn.max_length, 7);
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
  TestEdit edit(skin_, 1, text, sizeof(text), kFont, kKeptFlags,
                base::Point{0, 0}, /*width=*/2);
  Type(edit, "a");
  EXPECT_EQ(edit.text(), "");
}

TEST_F(EditFieldTest, ASpaceIsAcceptedInAnyStyleButNotFirst) {
  char text[8] = "";
  TestEdit edit(skin_, 1, text, sizeof(text), kFont, kKeptFlags,
                base::Point{0, 0}, 100, 9, TestEdit::kNumeric);
  Type(edit, " 1 1");
  EXPECT_EQ(edit.text(), "1 1");
}

TEST_F(EditFieldTest, NumericFieldsTakeOnlyDigits) {
  char text[8] = "";
  TestEdit edit(skin_, 1, text, sizeof(text), kFont, kKeptFlags,
                base::Point{0, 0}, 100, 9, TestEdit::kNumeric);
  Type(edit, "a,1");
  EXPECT_EQ(edit.text(), "1");
}

TEST_F(EditFieldTest, AlphaFieldsTakeOnlyLetters) {
  char text[8] = "";
  TestEdit edit(skin_, 1, text, sizeof(text), kFont, kKeptFlags,
                base::Point{0, 0}, 100, 9, TestEdit::kAlpha);
  Type(edit, "1,a");
  EXPECT_EQ(edit.text(), "a");
}

TEST_F(EditFieldTest, AlphanumericFieldsAlsoTakePunctuation) {
  char text[8] = "";
  TestEdit edit(skin_, 1, text, sizeof(text), kFont, kKeptFlags,
                base::Point{0, 0}, 100, 9, TestEdit::kAlphanumeric);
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
