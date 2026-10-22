// Tests for TextLabel: where and how it prints its text, clipped or whole,
// and that it follows the text, colour and clip width it is given.

#include "game/ui/text_label.h"

#include <cstddef>

#include "base/point.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/font_id.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "gtest/gtest.h"

namespace game {

namespace {

const TextColor kColor5 = engine::gfx::PaletteIndex{5};
const TextColor kColor7 = engine::gfx::PaletteIndex{7};

class TextLabelTest : public testing::Test {
 protected:
  // Draws the label whether or not it is flagged, and returns the call it made
  // on the skin, PrintLabel() or PrintClipped() (`width` tells which).
  FakeWidgetSkin::LabelCall Draw() {
    const size_t before = PrintCount();
    label_.DrawIfNeeded(view_, true);
    EXPECT_EQ(PrintCount(), before + 1);
    return clip_ ? skin_.clipped_calls.back() : skin_.label_calls.back();
  }
  [[nodiscard]] size_t PrintCount() const {
    return skin_.label_calls.size() + skin_.clipped_calls.size();
  }

  FakeWidgetSkin skin_;
  char text_[16] = "Hello";
  TextLabel label_{skin_,
                   text_,
                   20,
                   30,
                   kColor5,
                   FakeFont::kLarge,
                   TextPrintType::TPF_RIGHT};
  bool clip_ = false;  // Whether the next Draw() is expected to clip.
  PixelView view_;
};

TEST_F(TextLabelTest, PrintsItsTextWholeAtItsCorner) {
  const FakeWidgetSkin::LabelCall printed = Draw();
  EXPECT_EQ(PrintCount(), 1);
  EXPECT_EQ(skin_.label_calls.size(), 1);
  EXPECT_EQ(printed.text, "Hello");
  EXPECT_EQ(printed.at, (base::Point{20, 30}));
  EXPECT_EQ(printed.color, kColor5);
  EXPECT_EQ(printed.font, FontId{FakeFont::kLarge});
  EXPECT_EQ(printed.flags, TextPrintType::TPF_RIGHT);
  EXPECT_EQ(printed.width, -1);
}

TEST_F(TextLabelTest, ReportsHowItPrints) {
  EXPECT_EQ(label_.text(), text_);
  EXPECT_EQ(label_.color(), kColor5);
  EXPECT_EQ(label_.font(), FontId{FakeFont::kLarge});
  EXPECT_EQ(label_.font().As<FakeFont>(), FakeFont::kLarge);
  EXPECT_EQ(label_.print_flags(), TextPrintType::TPF_RIGHT);
}

TEST_F(TextLabelTest, TakesNoInput) {
  EXPECT_EQ(label_.region().width(), 1);
  EXPECT_EQ(label_.region().height(), 1);
}

TEST_F(TextLabelTest, ClipsToTheClipWidth) {
  label_.set_clip_width(40);
  clip_ = true;
  const FakeWidgetSkin::LabelCall clipped = Draw();
  EXPECT_EQ(clipped.width, 40);
  EXPECT_EQ(skin_.clipped_calls.size(), 1);
  EXPECT_EQ(clipped.at, (base::Point{20, 30}));
  EXPECT_EQ(clipped.text, "Hello");

  label_.set_clip_width(-1);
  clip_ = false;
  EXPECT_EQ(Draw().width, -1);
}

// The label points at the text rather than copying it, so an edit to the
// buffer shows at the next draw.
TEST_F(TextLabelTest, ShowsEditsToItsBuffer) {
  text_[0] = 'J';
  EXPECT_EQ(Draw().text, "Jello");
}

TEST_F(TextLabelTest, FollowsANewTextAndColour) {
  static constexpr char kOther[] = "Other";
  label_.set_text(kOther);
  label_.set_color(kColor7);
  const FakeWidgetSkin::LabelCall printed = Draw();
  EXPECT_EQ(printed.text, "Other");
  EXPECT_EQ(printed.color, kColor7);
}

TEST_F(TextLabelTest, PrintsNothingWithoutText) {
  label_.set_text(nullptr);
  label_.DrawIfNeeded(view_, true);
  EXPECT_EQ(PrintCount(), 0);
}

}  // namespace
}  // namespace game
