// Tests for CheckBox: which clicks tick the box, and which leave it as it
// was. Also holds a test of the font an EditClass measures its text with.

#include "game/ui/checkbox.h"

#include <cstddef>
#include <span>

#include "base/point.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/button.h"
#include "game/ui/edit.h"
#include "game/ui/gadget.h"
#include "gtest/gtest.h"

namespace game {

// Draws nothing; the check box's logic is what is under test.
struct CheckBoxTestSkin {
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static void Draw_Check_Box(PixelView& /*view*/, int /*x*/, int /*y*/,
                             int /*w*/, int /*h*/, bool /*on*/) {}
};

// Records the font and flags an edit field measures its text with, and
// strips flag 1 in Edit_Flags() the way Red Alert's skin strips TPF_CENTER.
// Draws nothing.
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
  static PrintFlags Edit_Flags(PrintFlags flags) { return flags / 2 * 2; }
  static FontStyle FontStyleFor(Font font, PrintFlags flags) {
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

constexpr int kId = 7;

// Exposes Action(), which Gadget::Input() calls.
class TestCheckBox : public CheckBox<CheckBoxTestSkin> {
 public:
  TestCheckBox() : CheckBox<CheckBoxTestSkin>(kId, base::Point{10, 10}) {}
  using CheckBox<CheckBoxTestSkin>::Action;
};

class CheckBoxTest : public testing::Test {
 protected:
  TestCheckBox box_;
};

TEST_F(CheckBoxTest, ClickTurnsTheBoxOnAndReportsIt) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftPress, key, base::Point{12, 12});
  key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{12, 12});
  EXPECT_TRUE(box_.is_on());
  EXPECT_EQ(key, engine::window::ButtonKey(kId));
}

// A release that did not end a press on the box (the press began elsewhere)
// returns no ID, so the box must not change: the dialog would never learn of
// it, and would apply a setting the box no longer shows.
TEST_F(CheckBoxTest, ReleaseWithoutAPressLeavesTheBoxAlone) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{12, 12});
  EXPECT_FALSE(box_.is_on());
  EXPECT_NE(key, engine::window::ButtonKey(kId));
}

// Released off the box, the click is no click: Button reports no ID for
// it, so the box must stay as it was.
TEST_F(CheckBoxTest, ReleaseOffTheBoxLeavesItAlone) {
  engine::window::KeyNumber key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftPress, key, base::Point{12, 12});
  key = engine::window::KN_NONE;
  box_.Action(Gadget::InputFlags::kLeftRelease, key, base::Point{40, 40});
  EXPECT_FALSE(box_.is_on());
  EXPECT_NE(key, engine::window::ButtonKey(kId));
}

TEST(TextWidgetFontTest, EditFieldKeepsItsFontThroughEditFlags) {
  char text[8] = "abc";
  const EditClass<FontRecordingSkin> edit(1, text, sizeof(text), /*font=*/7,
                                          /*flags=*/3, base::Point{0, 0});
  EXPECT_EQ(FontRecordingSkin::last_font, 7);
  EXPECT_EQ(FontRecordingSkin::last_flags, 2);
}

}  // namespace
}  // namespace game
