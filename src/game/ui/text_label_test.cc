// Tests for TextLabel: where and how it prints its text, clipped or whole,
// and that it follows the text, colour and clip width it is given.

#include "game/ui/text_label.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "gtest/gtest.h"

namespace game {

namespace {

enum class TextLabelFont { kSmall, kLarge };
enum class TextLabelPrintFlags { kNone, kRight };

// What the test skin below records of a printed label.
struct TextLabelPrint {
  std::string text;
  base::Point position;
  int color = 0;
  TextLabelFont font = TextLabelFont::kSmall;
  TextLabelPrintFlags flags = TextLabelPrintFlags::kNone;
  int clip_width = -1;  // -1: printed whole
};

}  // namespace

// Draws nothing, but records the last label it was asked to print.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the WidgetSkin concept names, as never emitted.
struct TextLabelTestSkin {
  using TextColor = int;
  using Font = TextLabelFont;
  using PrintFlags = TextLabelPrintFlags;
  struct LabelData {
    int timeout = 0;
  };

  // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
  static inline int print_count = 0;
  static inline TextLabelPrint printed{};
  // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}

  static void Print_Label(PixelView& /*view*/, const std::string_view text,
                          const int x, const int y, const TextColor color,
                          const Font font, const PrintFlags flags) {
    ++print_count;
    printed = TextLabelPrint{.text = std::string(text),
                             .position = base::Point{x, y},
                             .color = color,
                             .font = font,
                             .flags = flags,
                             .clip_width = -1};
  }
  static void Print_Clipped(PixelView& /*view*/, const std::string_view text,
                            const int x, const int y, const TextColor color,
                            const Font font, const PrintFlags flags,
                            const int width) {
    ++print_count;
    printed = TextLabelPrint{.text = std::string(text),
                             .position = base::Point{x, y},
                             .color = color,
                             .font = font,
                             .flags = flags,
                             .clip_width = width};
  }
};

namespace {

using TestLabel = TextLabel<TextLabelTestSkin>;
using Font = TextLabelTestSkin::Font;
using PrintFlags = TextLabelTestSkin::PrintFlags;

class TextLabelTest : public testing::Test {
 protected:
  TextLabelTest() {
    TextLabelTestSkin::print_count = 0;
    TextLabelTestSkin::printed = {};
  }

  // Draws the label whether or not it is flagged, and returns what it printed.
  const TextLabelPrint& Draw() {
    label_.DrawIfNeeded(view_, true);
    return TextLabelTestSkin::printed;
  }

  char text_[16] = "Hello";
  TestLabel label_{text_, 20, 30, 5, Font::kLarge, PrintFlags::kRight};
  PixelView view_;
};

TEST_F(TextLabelTest, PrintsItsTextWholeAtItsCorner) {
  const TextLabelPrint& printed = Draw();
  EXPECT_EQ(TextLabelTestSkin::print_count, 1);
  EXPECT_EQ(printed.text, "Hello");
  EXPECT_EQ(printed.position, (base::Point{20, 30}));
  EXPECT_EQ(printed.color, 5);
  EXPECT_EQ(printed.font, Font::kLarge);
  EXPECT_EQ(printed.flags, PrintFlags::kRight);
  EXPECT_EQ(printed.clip_width, -1);
}

TEST_F(TextLabelTest, ReportsHowItPrints) {
  EXPECT_EQ(label_.text(), text_);
  EXPECT_EQ(label_.color(), 5);
  EXPECT_EQ(label_.font(), Font::kLarge);
  EXPECT_EQ(label_.print_flags(), PrintFlags::kRight);
}

TEST_F(TextLabelTest, TakesNoInput) {
  EXPECT_EQ(label_.region().width(), 1);
  EXPECT_EQ(label_.region().height(), 1);
}

TEST_F(TextLabelTest, ClipsToTheClipWidth) {
  label_.set_clip_width(40);
  EXPECT_EQ(Draw().clip_width, 40);

  label_.set_clip_width(-1);
  EXPECT_EQ(Draw().clip_width, -1);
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
  label_.set_color(7);
  const TextLabelPrint& printed = Draw();
  EXPECT_EQ(printed.text, "Other");
  EXPECT_EQ(printed.color, 7);
}

TEST_F(TextLabelTest, KeepsTheGamesLabelData) {
  EXPECT_EQ(label_.label_data().timeout, 0);
  label_.label_data().timeout = 90;
  const TestLabel& label = label_;
  EXPECT_EQ(label.label_data().timeout, 90);
}

}  // namespace
}  // namespace game
