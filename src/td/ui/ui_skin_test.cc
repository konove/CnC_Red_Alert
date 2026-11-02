// Tests UiSkin's edit field text: the "_" cursor it draws after the text while
// the field has the focus.

#include "td/ui/ui_skin.h"

#include <string_view>

#include "base/point.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_color.h"
#include "gtest/gtest.h"
#include "td/core/defines.h"
#include "td/startup/ui_test_util.h"
#include "td/ui/dialog.h"

namespace td {
namespace {

// UiFixture's fonts are all one 6x10 block font, so the cursor is a solid
// block like any other character. The skin prints the gradient font and the
// others apart, so each test runs with both.
class UiSkinEditTextTest : public UiFixture,
                           public testing::WithParamInterface<FontType> {
 protected:
  static constexpr int kWidth = 200;
  static constexpr int kHeight = 20;
  static constexpr base::Point kAt{10, 0};
  static constexpr std::string_view kText = "AB";

  static int WidthOf(const std::string_view text) {
    return StringPixelWidth(TextFontStyle(GetParam(), TPF_NOSHADOW), text);
  }

  // Draws kText in a 100-pixel field that takes `max_length` characters.
  void Draw(const bool focused, const int max_length = 10) {
    kUiSkin.DrawEditText(page_.view(), kText, kAt, 100,
                         game::TextColor{engine::gfx::PaletteIndex{200}},
                         GetParam(), TPF_NOSHADOW, focused, max_length);
  }

  // The number of pixels drawn in the columns from `left` up to `right`.
  int InkBetween(const int left, const int right) {
    int count = 0;
    for (int y = 0; y < kHeight; ++y) {
      for (int x = left; x < right; ++x) {
        count += page_.view().GetPixel(x, y) != game::kTransparentBlack ? 1 : 0;
      }
    }
    return count;
  }

  // Where the cursor starts: after the text, inside the field's 1-pixel
  // border. The column past it skips the pixel the text's last glyph reaches
  // beyond its step.
  static int CursorX() { return kAt.x() + 1 + WidthOf(kText); }

  PixelBuffer page_{kWidth, kHeight};
};

TEST_P(UiSkinEditTextTest, AFocusedFieldDrawsTheCursorAfterItsText) {
  Draw(true);

  EXPECT_GT(InkBetween(CursorX() + 1, CursorX() + WidthOf("_")), 0);
}

TEST_P(UiSkinEditTextTest, AFieldWithoutTheFocusDrawsNoCursor) {
  Draw(false);

  EXPECT_GT(InkBetween(0, CursorX()), 0);
  EXPECT_EQ(InkBetween(CursorX() + 1, kWidth), 0);
}

TEST_P(UiSkinEditTextTest, AFullFieldDrawsNoCursor) {
  Draw(true, static_cast<int>(kText.size()));

  EXPECT_EQ(InkBetween(CursorX() + 1, kWidth), 0);
}

INSTANTIATE_TEST_SUITE_P(Fonts, UiSkinEditTextTest,
                         testing::Values(FontType::k6Point,
                                         FontType::k6PointGradient));

}  // namespace
}  // namespace td
