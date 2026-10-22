// Tests for ShapeButton: the size its shape file gives it, and which frame of
// that file it draws for each state.

#include "game/ui/shape_button.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "base/point.h"
#include "base/rect.h"
#include "base/unaligned.h"
#include "engine/gfx/pixel_buffer.h"
#include "gtest/gtest.h"

namespace game {

// Draws nothing, but records the last frame it was asked to draw and counts
// the calls.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the StaticWidgetSkin concept names, as never
// emitted.
struct ShapeButtonTestSkin {
  // NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
  static inline int draw_count = 0;
  static inline const std::byte* drawn_shapes = nullptr;
  static inline int drawn_frame = -1;
  static inline base::Point drawn_position{};
  // NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
  static void Draw_Shape(PixelView& /*view*/,
                         const std::span<const std::byte> shapes,
                         const int frame, const int x, const int y) {
    ++draw_count;
    drawn_shapes = shapes.data();
    drawn_frame = frame;
    drawn_position = base::Point{x, y};
  }
};

namespace {

using TestButton = ShapeButton<ShapeButtonTestSkin>;

constexpr int kId = 3;
constexpr int kWidth = 16;
constexpr int kHeight = 12;

// The header of a shape file whose frames are kWidth by kHeight: all a button
// reads of its shapes, since the skin does the drawing.
std::span<const std::byte> Shapes() {
  static const std::array<std::byte, 14> kShapes = [] {
    std::array<std::byte, 14> header{};
    base::WriteUnaligned<uint16_t>(std::span(header).subspan(6), kWidth);
    base::WriteUnaligned<uint16_t>(std::span(header).subspan(8), kHeight);
    return header;
  }();
  return kShapes;
}

class ShapeButtonTest : public testing::Test {
 protected:
  ShapeButtonTest() {
    ShapeButtonTestSkin::draw_count = 0;
    ShapeButtonTestSkin::drawn_shapes = nullptr;
    ShapeButtonTestSkin::drawn_frame = -1;
    ShapeButtonTestSkin::drawn_position = base::Point{};
  }

  // Draws `button` and returns the frame the skin was asked for.
  int DrawnFrame(TestButton& button) {
    button.DrawIfNeeded(view_, /*forced=*/true);
    return ShapeButtonTestSkin::drawn_frame;
  }

  TestButton button_{kId, Shapes(), base::Point{30, 40}};
  PixelView view_;
};

TEST_F(ShapeButtonTest, IsAsBigAsTheFramesOfItsShapes) {
  EXPECT_EQ(button_.region(), (base::Rect{30, 40, kWidth, kHeight}));
}

TEST_F(ShapeButtonTest, DrawsItsShapesAtItsPosition) {
  button_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ShapeButtonTestSkin::draw_count, 1);
  EXPECT_EQ(ShapeButtonTestSkin::drawn_shapes, Shapes().data());
  EXPECT_EQ(ShapeButtonTestSkin::drawn_position, (base::Point{30, 40}));
}

TEST_F(ShapeButtonTest, AButtonBuiltWithOnlyAnIdHasNoSizeAndDrawsNothing) {
  TestButton button(kId);
  EXPECT_EQ(button.region(), (base::Rect{}));
  button.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ShapeButtonTestSkin::draw_count, 0);
}

TEST_F(ShapeButtonTest, SetShapesSizesAButtonBuiltWithOnlyAnId) {
  TestButton button(kId);
  button.SetPosition(base::Point{5, 6});
  button.SetShapes(Shapes());
  EXPECT_EQ(button.region(), (base::Rect{5, 6, kWidth, kHeight}));
  button.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ShapeButtonTestSkin::draw_count, 1);
}

TEST_F(ShapeButtonTest, EmptyShapesLeaveTheButtonWithNoSizeAndUndrawn) {
  button_.SetShapes({});
  EXPECT_EQ(button_.region(), (base::Rect{30, 40, 0, 0}));
  button_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(ShapeButtonTestSkin::draw_count, 0);
}

TEST_F(ShapeButtonTest, ShowsTheUpFrameRaisedAndTheDownFramePressed) {
  EXPECT_EQ(DrawnFrame(button_), TestButton::kUpFrame);
  button_.ShowPressed();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kDownFrame);
  button_.ShowRaised();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kUpFrame);
}

TEST_F(ShapeButtonTest, IgnoresItsOnStateUnlessItShowsIt) {
  button_.TurnOn();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kUpFrame);
}

TEST_F(ShapeButtonTest, ShowsTheOffAndOnFramesWhenItShowsItsOnState) {
  button_.set_shows_on_state(true);
  button_.ShowPressed();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kOffFrame);
  button_.TurnOn();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kOnFrame);
  button_.TurnOff();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kOffFrame);
}

TEST_F(ShapeButtonTest, ShowsTheDisabledFrameWhilePressed) {
  button_.ShowPressed();
  button_.Disable();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kDisabledFrame);
  button_.Enable();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kDownFrame);
}

TEST_F(ShapeButtonTest, ShowsTheDisabledFrameWhileOnWhenItShowsItsOnState) {
  button_.set_shows_on_state(true);
  button_.TurnOn();
  button_.Disable();
  EXPECT_EQ(DrawnFrame(button_), TestButton::kDisabledFrame);
}

}  // namespace
}  // namespace game
