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
#include "game/ui/fake_widget_skin.h"
#include "gtest/gtest.h"

namespace game {
namespace {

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
  // Draws `button` and returns the frame the skin was asked for.
  int DrawnFrame(ShapeButton& button) {
    button.DrawIfNeeded(view_, /*forced=*/true);
    return skin_.shape_calls.back().frame;
  }

  FakeWidgetSkin skin_;
  ShapeButton button_{skin_, kId, Shapes(), base::Point{30, 40}};
  PixelView view_;
};

TEST_F(ShapeButtonTest, IsAsBigAsTheFramesOfItsShapes) {
  EXPECT_EQ(button_.region(), (base::Rect{30, 40, kWidth, kHeight}));
}

TEST_F(ShapeButtonTest, DrawsItsShapesAtItsPosition) {
  button_.DrawIfNeeded(view_, /*forced=*/true);
  ASSERT_EQ(skin_.shape_calls.size(), 1);
  EXPECT_EQ(skin_.shape_calls.back().shapes.data(), Shapes().data());
  EXPECT_EQ(skin_.shape_calls.back().at, (base::Point{30, 40}));
}

TEST_F(ShapeButtonTest, AButtonBuiltWithOnlyAnIdHasNoSizeAndDrawsNothing) {
  ShapeButton button(skin_, kId);
  EXPECT_EQ(button.region(), (base::Rect{}));
  button.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_TRUE(skin_.shape_calls.empty());
}

TEST_F(ShapeButtonTest, SetShapesSizesAButtonBuiltWithOnlyAnId) {
  ShapeButton button(skin_, kId);
  button.SetPosition(base::Point{5, 6});
  button.SetShapes(Shapes());
  EXPECT_EQ(button.region(), (base::Rect{5, 6, kWidth, kHeight}));
  button.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(skin_.shape_calls.size(), 1);
}

TEST_F(ShapeButtonTest, EmptyShapesLeaveTheButtonWithNoSizeAndUndrawn) {
  button_.SetShapes({});
  EXPECT_EQ(button_.region(), (base::Rect{30, 40, 0, 0}));
  button_.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_TRUE(skin_.shape_calls.empty());
}

TEST_F(ShapeButtonTest, ShowsTheUpFrameRaisedAndTheDownFramePressed) {
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kUpFrame);
  button_.ShowPressed();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kDownFrame);
  button_.ShowRaised();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kUpFrame);
}

TEST_F(ShapeButtonTest, IgnoresItsOnStateUnlessItShowsIt) {
  button_.TurnOn();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kUpFrame);
}

TEST_F(ShapeButtonTest, ShowsTheOffAndOnFramesWhenItShowsItsOnState) {
  button_.set_shows_on_state(true);
  button_.ShowPressed();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kOffFrame);
  button_.TurnOn();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kOnFrame);
  button_.TurnOff();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kOffFrame);
}

TEST_F(ShapeButtonTest, ShowsTheDisabledFrameWhilePressed) {
  button_.ShowPressed();
  button_.Disable();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kDisabledFrame);
  button_.Enable();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kDownFrame);
}

TEST_F(ShapeButtonTest, ShowsTheDisabledFrameWhileOnWhenItShowsItsOnState) {
  button_.set_shows_on_state(true);
  button_.TurnOn();
  button_.Disable();
  EXPECT_EQ(DrawnFrame(button_), ShapeButton::kDisabledFrame);
}

}  // namespace
}  // namespace game
