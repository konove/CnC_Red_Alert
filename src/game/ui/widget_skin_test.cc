// Tests for WidgetSkin through FakeWidgetSkin: the fake implements the whole
// interface, can be built before main() like the games' skins, answers its
// queries with the documented values and records what it is asked to draw.

#include "game/ui/widget_skin.h"

#include <type_traits>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/font_id.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "gtest/gtest.h"

namespace game {
namespace {

static_assert(!std::is_abstract_v<FakeWidgetSkin>);
static_assert(std::is_base_of_v<WidgetSkin, FakeWidgetSkin>);
static_assert(!std::is_copy_constructible_v<FakeWidgetSkin>);

// Built at compile time, as the games' kUiSkin must be for the sidebar
// buttons constructed before main().
constinit FakeWidgetSkin constant_skin{};

TEST(FakeWidgetSkinTest, IsConstantInitializedWithTheDefaultMetrics) {
  const WidgetMetrics metrics = constant_skin.Metrics();
  EXPECT_EQ(metrics.gauge_thumb_pixels, 4);
  EXPECT_EQ(metrics.edit_height_pad, 1);
  EXPECT_TRUE(metrics.list_out_of_range_selects_first);
}

TEST(FakeWidgetSkinTest, ReturnsTheMetricsItWasBuiltWith) {
  const FakeWidgetSkin fake({.gauge_thumb_pixels = 8,
                             .edit_height_pad = 2,
                             .list_out_of_range_selects_first = false});
  const WidgetSkin& skin = fake;
  EXPECT_EQ(skin.Metrics().gauge_thumb_pixels, 8);
  EXPECT_EQ(skin.Metrics().edit_height_pad, 2);
  EXPECT_FALSE(skin.Metrics().list_out_of_range_selects_first);
}

TEST(FakeWidgetSkinTest, AnswersTheTextQueries) {
  const FakeWidgetSkin fake;
  const WidgetSkin& skin = fake;
  EXPECT_STREQ(skin.TextString(7), "text 7");
  EXPECT_EQ(skin.TextString(FakeWidgetSkin::kMissingText), nullptr);
  EXPECT_EQ(skin.TextWidth(FakeFont::kSmall, TextPrintType::TPF_NONE, "abc"),
            18);
  EXPECT_EQ(skin.TextHeight(FakeFont::kSmall, TextPrintType::TPF_NONE), 8);
  EXPECT_EQ(skin.Scale(10, 1, 3), 3);
  EXPECT_EQ(skin.Scale(10, 1, 0), 0);
  EXPECT_EQ(
      skin.EditFlags(TextPrintType::TPF_CENTER | TextPrintType::TPF_NOSHADOW),
      TextPrintType::TPF_NOSHADOW);
  EXPECT_EQ(PaletteIndexOf(skin.EditDefaultColor()),
            engine::gfx::PaletteIndex{4});
  EXPECT_EQ(skin.GaugeFillColor(), engine::gfx::PaletteIndex{9});
}

TEST(FakeWidgetSkinTest, MeasuresTextByTheMetricsItWasBuiltWith) {
  const FakeWidgetSkin fake(FakeWidgetSkin::kRedAlertMetrics,
                            {.char_width = 8, .line_height = 9});
  const WidgetSkin& skin = fake;
  EXPECT_EQ(skin.TextWidth(FakeFont::kLarge, TextPrintType::TPF_NONE, "abc"),
            24);
  EXPECT_EQ(skin.TextHeight(FakeFont::kLarge, TextPrintType::TPF_NONE), 9);
}

TEST(FakeWidgetSkinTest, KeepsEachTextItReturned) {
  const FakeWidgetSkin fake;
  const WidgetSkin& skin = fake;
  const char* const first = skin.TextString(1);
  for (int id = 2; id < 100; ++id) {
    static_cast<void>(skin.TextString(id));
  }
  EXPECT_STREQ(first, "text 1");
  EXPECT_EQ(fake.text_string_calls.size(), 99U);
  EXPECT_EQ(fake.text_string_calls.back(), 99);
}

TEST(FakeWidgetSkinTest, RecordsEveryCallInOrder) {
  const FakeWidgetSkin fake;
  const WidgetSkin& skin = fake;
  PixelView view;

  // A gauge draws its body, then its thumb.
  skin.DrawGaugeBox(view, base::Rect{1, 2, 30, 4}, false);
  skin.DrawGaugeBox(view, base::Rect{9, 2, 4, 4}, true);
  ASSERT_EQ(fake.gauge_box_calls.size(), 2U);
  EXPECT_EQ(fake.gauge_box_calls.front().box, (base::Rect{1, 2, 30, 4}));
  EXPECT_FALSE(fake.gauge_box_calls.front().raised);
  EXPECT_EQ(fake.gauge_box_calls.back().box, (base::Rect{9, 2, 4, 4}));
  EXPECT_TRUE(fake.gauge_box_calls.back().raised);

  skin.DrawCheckBox(view, base::Rect{5, 6, 7, 8}, true);
  ASSERT_EQ(fake.check_box_calls.size(), 1U);
  EXPECT_EQ(fake.check_box_calls.back().box, (base::Rect{5, 6, 7, 8}));
  EXPECT_TRUE(fake.check_box_calls.back().on);

  skin.PrintClipped(view, "clipped", base::Point{3, 4},
                    engine::gfx::PaletteIndex{12}, FakeFont::kLarge,
                    TextPrintType::TPF_RIGHT, 40);
  ASSERT_EQ(fake.clipped_calls.size(), 1U);
  EXPECT_TRUE(fake.label_calls.empty());
  const FakeWidgetSkin::LabelCall& clipped = fake.clipped_calls.back();
  EXPECT_EQ(clipped.text, "clipped");
  EXPECT_EQ(clipped.at, (base::Point{3, 4}));
  EXPECT_EQ(PaletteIndexOf(clipped.color), engine::gfx::PaletteIndex{12});
  EXPECT_EQ(clipped.font, FakeFont::kLarge);
  EXPECT_EQ(clipped.flags, TextPrintType::TPF_RIGHT);
  EXPECT_EQ(clipped.width, 40);
}

TEST(FakeWidgetSkinTest, CountsTheQueriesWithoutArguments) {
  const FakeWidgetSkin fake;
  const WidgetSkin& skin = fake;
  static_cast<void>(skin.GaugeFillColor());
  static_cast<void>(skin.EditDefaultColor());
  static_cast<void>(skin.EditDefaultColor());
  static_cast<void>(skin.EditFlags(TextPrintType::TPF_CENTER));
  EXPECT_EQ(fake.gauge_fill_color_calls, 1);
  EXPECT_EQ(fake.edit_default_color_calls, 2);
  ASSERT_EQ(fake.edit_flags_calls.size(), 1U);
  EXPECT_EQ(fake.edit_flags_calls.back(), TextPrintType::TPF_CENTER);
}

}  // namespace
}  // namespace game
