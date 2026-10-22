// Tests for TextButton: the size its text gives it, the copy of the text it
// keeps, and how it asks the skin to draw its box and caption.

#include "game/ui/text_button.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "gtest/gtest.h"

namespace game {
namespace {

// What the test skin below records of a text button's box and caption.
enum class TextButtonFont { kSmall, kLarge };
enum class TextButtonPrintFlags { kNone, kShadow };

struct TextButtonBox {
  base::Rect region;
  TextButtonFont font = TextButtonFont::kSmall;
  TextButtonPrintFlags flags = TextButtonPrintFlags::kNone;
  bool disabled = false;
  bool pressed = false;
};
struct TextButtonCaption {
  std::string text;
  base::Point position;
  TextButtonFont font = TextButtonFont::kSmall;
  TextButtonPrintFlags flags = TextButtonPrintFlags::kNone;
  bool disabled = false;
  bool pressed = false;
  bool on = false;
};

}  // namespace

// Measures text in a 6-pixel fixed font 7 pixels high, looks up three text
// numbers (1 and 2, and 9 which the table lacks), draws nothing, and records
// the last box and caption it was asked to draw.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the StaticWidgetSkin concept names, as never
// emitted.
struct TextButtonTestSkin {
  using Font = TextButtonFont;
  using PrintFlags = TextButtonPrintFlags;

  static constexpr int kTextNone = 0;
  static constexpr int kMissingText = 9;

  // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
  static inline TextButtonBox box{};
  static inline int caption_count = 0;
  static inline TextButtonCaption caption{};
  // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)

  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}

  static const char* Text_String(const int id) {
    switch (id) {
      case 1:
        return "Accept";
      case 2:
        return "No";
      default:
        return nullptr;
    }
  }
  static int Text_Width(const Font font, PrintFlags /*flags*/,
                        const std::string_view text) {
    return static_cast<int>(text.size()) * (font == Font::kLarge ? 8 : 6);
  }
  static int Text_Height(const Font font, PrintFlags /*flags*/) {
    return font == Font::kLarge ? 9 : 7;
  }

  static void Draw_Button_Box(PixelView& /*view*/, const int x, const int y,
                              const int width, const int height,
                              const Font font, const PrintFlags flags,
                              const bool disabled, const bool pressed) {
    box = TextButtonBox{.region = base::Rect{x, y, width, height},
                        .font = font,
                        .flags = flags,
                        .disabled = disabled,
                        .pressed = pressed};
  }
  static void Print_Button_Text(PixelView& /*view*/,
                                const std::string_view text, const int x,
                                const int y, const Font font,
                                const PrintFlags flags, const bool disabled,
                                const bool pressed, const bool on) {
    ++caption_count;
    caption = TextButtonCaption{.text = std::string(text),
                                .position = base::Point{x, y},
                                .font = font,
                                .flags = flags,
                                .disabled = disabled,
                                .pressed = pressed,
                                .on = on};
  }
};

namespace {

using TestButton = TextButton<TextButtonTestSkin>;
using Font = TextButtonTestSkin::Font;
using PrintFlags = TextButtonTestSkin::PrintFlags;

constexpr int kId = 4;
constexpr base::Point kPosition{30, 40};

class TextButtonTest : public testing::Test {
 protected:
  TextButtonTest() {
    TextButtonTestSkin::box = {};
    TextButtonTestSkin::caption_count = 0;
    TextButtonTestSkin::caption = {};
  }

  // Draws `button` whether or not it is flagged.
  void Draw(TestButton& button) { button.DrawIfNeeded(view_, true); }

  PixelView view_;
};

TEST_F(TextButtonTest, FitsItsTextWhenGivenNoSize) {
  const TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone,
                          kPosition);
  // Six 6-pixel letters and 4 pixels each side; a 7-pixel line and 1 above
  // and below.
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (6 * 6) + 8, 7 + 2}));
}

TEST_F(TextButtonTest, FitsTheTextInItsOwnFont) {
  const TestButton button(kId, "OK", Font::kLarge, PrintFlags::kNone,
                          kPosition);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (2 * 8) + 8, 9 + 2}));
}

TEST_F(TextButtonTest, KeepsAGivenSize) {
  const TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone,
                          kPosition, 80, 14);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, 80, 14}));
}

TEST_F(TextButtonTest, FitsOnlyTheSideGivenAsMinusOne) {
  const TestButton wide(kId, "OK", Font::kSmall, PrintFlags::kNone, kPosition,
                        80);
  EXPECT_EQ(wide.region(), (base::Rect{30, 40, 80, 9}));
  const TestButton tall(kId, "OK", Font::kSmall, PrintFlags::kNone, kPosition,
                        -1, 20);
  EXPECT_EQ(tall.region(), (base::Rect{30, 40, 20, 20}));
}

TEST_F(TextButtonTest, ShowsTheTextOfATextNumber) {
  TestButton button(kId, 1, Font::kSmall, PrintFlags::kNone, kPosition);
  EXPECT_EQ(button.width(), (6 * 6) + 8);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption.text, "Accept");
}

TEST_F(TextButtonTest, TheNoTextNumberLeavesItBlankAndNarrow) {
  TestButton button(kId, TextButtonTestSkin::kTextNone, Font::kSmall,
                    PrintFlags::kNone, kPosition);
  EXPECT_EQ(button.width(), 8);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption_count, 0);
}

TEST_F(TextButtonTest, ATextNumberTheTableLacksLeavesItBlank) {
  TestButton button(kId, TextButtonTestSkin::kMissingText, Font::kSmall,
                    PrintFlags::kNone, kPosition);
  EXPECT_EQ(button.width(), 8);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption_count, 0);
}

// The button keeps its own copy, so the caller's buffer may change or go.
TEST_F(TextButtonTest, KeepsACopyOfItsText) {
  std::string caption = "Ready";
  TestButton button(kId, caption, Font::kSmall, PrintFlags::kNone, kPosition);
  caption = "Changed";
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption.text, "Ready");

  std::string replacement = "Go";
  button.SetText(replacement);
  replacement.clear();
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption.text, "Go");
}

TEST_F(TextButtonTest, SetTextRedrawsButKeepsTheSize) {
  TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone, kPosition);
  button.CancelRedraw();
  button.SetText("Go");
  EXPECT_TRUE(button.IsToRedraw());
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (6 * 6) + 8, 9}));
}

TEST_F(TextButtonTest, SetTextResizesToTheNewTextWhenAsked) {
  TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone, kPosition,
                    80, 20);
  button.SetText("Go", true);
  EXPECT_EQ(button.region(), (base::Rect{30, 40, (2 * 6) + 8, 9}));
}

TEST_F(TextButtonTest, SetTextTakesATextNumber) {
  TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone, kPosition);
  button.SetText(2, true);
  EXPECT_EQ(button.width(), (2 * 6) + 8);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption.text, "No");
}

TEST_F(TextButtonTest, SetTextWithTheNoTextNumberChangesNothing) {
  TestButton button(kId, "Cancel", Font::kSmall, PrintFlags::kNone, kPosition);
  button.CancelRedraw();
  button.SetText(TextButtonTestSkin::kTextNone, true);
  EXPECT_FALSE(button.IsToRedraw());
  EXPECT_EQ(button.width(), (6 * 6) + 8);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::caption.text, "Cancel");
}

TEST_F(TextButtonTest, DrawsItsBoxAndCentersItsCaption) {
  TestButton button(kId, "OK", Font::kLarge, PrintFlags::kShadow, kPosition, 40,
                    12);
  Draw(button);

  const TextButtonBox& box = TextButtonTestSkin::box;
  EXPECT_EQ(box.region, (base::Rect{30, 40, 40, 12}));
  EXPECT_EQ(box.font, Font::kLarge);
  EXPECT_EQ(box.flags, PrintFlags::kShadow);
  EXPECT_FALSE(box.disabled);
  EXPECT_FALSE(box.pressed);

  // Centered on the pixel left of the middle, a pixel below the top.
  const TextButtonCaption& caption = TextButtonTestSkin::caption;
  EXPECT_EQ(caption.text, "OK");
  EXPECT_EQ(caption.position, (base::Point{30 + 20 - 1, 41}));
  EXPECT_EQ(caption.font, Font::kLarge);
  EXPECT_EQ(caption.flags, PrintFlags::kShadow);
}

TEST_F(TextButtonTest, DrawsItsState) {
  TestButton button(kId, "OK", Font::kSmall, PrintFlags::kNone, kPosition);
  button.ShowPressed();
  button.TurnOn();
  Draw(button);
  EXPECT_TRUE(TextButtonTestSkin::box.pressed);
  EXPECT_TRUE(TextButtonTestSkin::caption.pressed);
  EXPECT_TRUE(TextButtonTestSkin::caption.on);
  EXPECT_FALSE(TextButtonTestSkin::caption.disabled);

  button.Disable();
  Draw(button);
  EXPECT_TRUE(TextButtonTestSkin::box.disabled);
  EXPECT_TRUE(TextButtonTestSkin::caption.disabled);
}

TEST_F(TextButtonTest, DrawsNoCaptionWithoutText) {
  TestButton button(kId, "", Font::kSmall, PrintFlags::kNone, kPosition);
  Draw(button);
  EXPECT_EQ(TextButtonTestSkin::box.region, (base::Rect{30, 40, 8, 9}));
  EXPECT_EQ(TextButtonTestSkin::caption_count, 0);
}

}  // namespace
}  // namespace game
