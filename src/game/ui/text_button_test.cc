// Tests for TextButton: the size its text gives it, the copy of the text it
// keeps, and how it asks the skin to draw its box and caption.

#include "game/ui/text_button.h"

#include <string>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/font_id.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"
#include "gtest/gtest.h"

namespace game {
namespace {

using Font = FakeFont;
constexpr TextPrintType kNone = TextPrintType::TPF_NONE;
constexpr TextPrintType kShadow = TextPrintType::TPF_DROPSHADOW;

constexpr int kId = 4;
constexpr base::Point kPosition{30, 40};

// A skin that measures text in a 6-pixel fixed font 7 pixels high.
FakeWidgetSkin SmallSkin() {
  return FakeWidgetSkin({.gauge_thumb_pixels = 4,
                         .edit_height_pad = 1,
                         .list_out_of_range_selects_first = true},
                        {.char_width = 6, .line_height = 7});
}

class TextButtonTest : public testing::Test {
 protected:
  // Draws `button` whether or not it is flagged.
  void Draw(TextButton& button) { button.DrawIfNeeded(view_, true); }

  // The caption last printed.
  [[nodiscard]] const FakeWidgetSkin::ButtonTextCall& Caption() const
      ABSL_ATTRIBUTE_LIFETIME_BOUND {
    return skin_.button_text_calls.back();
  }

  FakeWidgetSkin skin_ = SmallSkin();
  PixelView view_;
};

TEST_F(TextButtonTest, FitsItsTextWhenGivenNoSize) {
  const TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition);
  // Six 6-pixel letters and 4 pixels each side; a 7-pixel line and 1 above
  // and below.
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (6 * 6) + 8, 7 + 2}));
}

// The size comes from the skin that measures the text.
TEST_F(TextButtonTest, FitsTheTextTheSkinMeasures) {
  const FakeWidgetSkin large({.gauge_thumb_pixels = 4,
                              .edit_height_pad = 1,
                              .list_out_of_range_selects_first = true},
                             {.char_width = 8, .line_height = 9});
  const TextButton button(large, kId, "OK", Font::kLarge, kNone, kPosition);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (2 * 8) + 8, 9 + 2}));
}

TEST_F(TextButtonTest, KeepsAGivenSize) {
  const TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition,
                          80, 14);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, 80, 14}));
}

TEST_F(TextButtonTest, FitsOnlyTheSideGivenAsMinusOne) {
  const TextButton wide(skin_, kId, "OK", Font::kSmall, kNone, kPosition, 80);
  EXPECT_EQ(wide.region(), (base::Rect{30, 40, 80, 9}));
  const TextButton tall(skin_, kId, "OK", Font::kSmall, kNone, kPosition, -1,
                        20);
  EXPECT_EQ(tall.region(), (base::Rect{30, 40, 20, 20}));
}

TEST_F(TextButtonTest, ShowsTheTextOfATextNumber) {
  TextButton button(skin_, kId, 1, Font::kSmall, kNone, kPosition);
  EXPECT_EQ(button.width(), (6 * 6) + 8);  // "text 1" is six letters.
  Draw(button);
  EXPECT_EQ(Caption().text, "text 1");
}

TEST_F(TextButtonTest, TheNoTextNumberLeavesItBlankAndNarrow) {
  TextButton button(skin_, kId, WidgetSkin::kTextNone, Font::kSmall, kNone,
                    kPosition);
  EXPECT_EQ(button.width(), 8);
  Draw(button);
  EXPECT_TRUE(skin_.button_text_calls.empty());
}

TEST_F(TextButtonTest, ATextNumberTheTableLacksLeavesItBlank) {
  TextButton button(skin_, kId, FakeWidgetSkin::kMissingText, Font::kSmall,
                    kNone, kPosition);
  EXPECT_EQ(button.width(), 8);
  Draw(button);
  EXPECT_TRUE(skin_.button_text_calls.empty());
}

// The button keeps its own copy, so the caller's buffer may change or go.
TEST_F(TextButtonTest, KeepsACopyOfItsText) {
  std::string caption = "Ready";
  TextButton button(skin_, kId, caption, Font::kSmall, kNone, kPosition);
  caption = "Changed";
  Draw(button);
  EXPECT_EQ(Caption().text, "Ready");

  std::string replacement = "Go";
  button.SetText(replacement);
  replacement.clear();
  Draw(button);
  EXPECT_EQ(Caption().text, "Go");
}

TEST_F(TextButtonTest, SetTextRedrawsButKeepsTheSize) {
  TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition);
  button.CancelRedraw();
  button.SetText("Go");
  EXPECT_TRUE(button.IsToRedraw());
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (6 * 6) + 8, 9}));
}

TEST_F(TextButtonTest, SetTextResizesToTheNewTextWhenAsked) {
  TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition, 80,
                    20);
  button.SetText("Go", true);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (2 * 6) + 8, 9}));
}

TEST_F(TextButtonTest, SetTextTakesATextNumber) {
  TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition);
  button.SetText(2, true);
  EXPECT_EQ(button.width(), (6 * 6) + 8);
  Draw(button);
  EXPECT_EQ(Caption().text, "text 2");
}

TEST_F(TextButtonTest, SetTextWithTheNoTextNumberChangesNothing) {
  TextButton button(skin_, kId, "Cancel", Font::kSmall, kNone, kPosition);
  button.CancelRedraw();
  button.SetText(WidgetSkin::kTextNone, true);
  EXPECT_FALSE(button.IsToRedraw());
  EXPECT_EQ(button.width(), (6 * 6) + 8);
  Draw(button);
  EXPECT_EQ(Caption().text, "Cancel");
}

TEST_F(TextButtonTest, DrawsItsBoxAndCentersItsCaption) {
  TextButton button(skin_, kId, "OK", Font::kLarge, kShadow, kPosition, 40, 12);
  Draw(button);

  const FakeWidgetSkin::ButtonBoxCall& box = skin_.button_box_calls.back();
  EXPECT_EQ(box.box, (base::Rect{30, 40, 40, 12}));
  EXPECT_EQ(box.font, FontId{Font::kLarge});
  EXPECT_EQ(box.flags, kShadow);
  EXPECT_FALSE(box.disabled);
  EXPECT_FALSE(box.pressed);

  // Centered on the pixel left of the middle, a pixel below the top.
  const FakeWidgetSkin::ButtonTextCall& caption = Caption();
  EXPECT_EQ(caption.text, "OK");
  EXPECT_EQ(caption.at, (base::Point{30 + 20 - 1, 41}));
  EXPECT_EQ(caption.font, FontId{Font::kLarge});
  EXPECT_EQ(caption.flags, kShadow);
}

TEST_F(TextButtonTest, DrawsItsState) {
  TextButton button(skin_, kId, "OK", Font::kSmall, kNone, kPosition);
  button.ShowPressed();
  button.TurnOn();
  Draw(button);
  EXPECT_TRUE(skin_.button_box_calls.back().pressed);
  EXPECT_TRUE(Caption().pressed);
  EXPECT_TRUE(Caption().on);
  EXPECT_FALSE(Caption().disabled);

  button.Disable();
  Draw(button);
  EXPECT_TRUE(skin_.button_box_calls.back().disabled);
  EXPECT_TRUE(Caption().disabled);
}

TEST_F(TextButtonTest, DrawsNoCaptionWithoutText) {
  TextButton button(skin_, kId, "", Font::kSmall, kNone, kPosition);
  Draw(button);
  EXPECT_EQ(skin_.button_box_calls.back().box, (base::Rect{30, 40, 8, 9}));
  EXPECT_TRUE(skin_.button_text_calls.empty());
}

}  // namespace
}  // namespace game
