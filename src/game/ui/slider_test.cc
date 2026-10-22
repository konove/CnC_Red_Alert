// Tests for Slider: where a press grabs the thumb or pages towards it.

#include "game/ui/slider.h"

#include <ranges>

#include "base/installed.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/fake_widget_skin.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {
namespace {

using engine::window::MouseButton;

// A horizontal slider 102 pixels long from x = 10, running from 0 to 100 with
// a thumb of 10, at 50: the thumb is drawn over x = 61 to 70.
class SliderTest : public testing::Test {
 protected:
  SliderTest() {
    slider_.SetMaximum(100);
    slider_.SetThumbSize(10);
    slider_.SetValue(50);
    gadgets_.Add(slider_);
  }

  // Presses the left button at `x` on the slider's middle row, and returns
  // the key the gadget list reports.
  engine::window::KeyNumber Press(const int x) {
    EXPECT_TRUE(input_.keyboard().PutClick(MouseButton::kLeft, false, x, 14));
    return gadgets_.Input(page_.view()).key;
  }

  // The last sunken box (the body) and raised box (the thumb) the skin was
  // asked to draw; empty if none was.
  [[nodiscard]] base::Rect Body() const { return LastBox(false); }
  [[nodiscard]] base::Rect ThumbBox() const { return LastBox(true); }
  [[nodiscard]] base::Rect LastBox(const bool raised) const {
    for (const auto& call : std::views::reverse(skin_.gauge_box_calls)) {
      if (call.raised == raised) {
        return call.box;
      }
    }
    return {};
  }

  FakeWidgetSkin skin_;
  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelBuffer page_{128, 64};
  Slider slider_{skin_, 5, base::Rect{10, 10, 102, 8}};
  GadgetList gadgets_;
};

// A press is judged where it happened: by the time the slider reads it, the
// mouse may have moved on.
TEST_F(SliderTest, APressOnTheThumbGrabsItWhereverTheMouseIsNow) {
  TheMouse().RecordPosition(100, 14);
  Press(65);
  EXPECT_TRUE(slider_.HoldsMouse());
  EXPECT_EQ(slider_.value(), 50);
}

TEST_F(SliderTest, APressOnTheThumbsFirstPixelGrabsIt) {
  TheMouse().RecordPosition(61, 14);
  Press(61);
  EXPECT_TRUE(slider_.HoldsMouse());
  EXPECT_EQ(slider_.value(), 50);
}

TEST_F(SliderTest, APressOnThePixelAfterTheThumbPagesDown) {
  TheMouse().RecordPosition(71, 14);
  EXPECT_EQ(Press(71), engine::window::KN_NONE);
  EXPECT_FALSE(slider_.HoldsMouse());
  EXPECT_EQ(slider_.value(), 60);
}

TEST_F(SliderTest, APressBeforeTheThumbPagesUp) {
  TheMouse().RecordPosition(60, 14);
  EXPECT_EQ(Press(60), engine::window::KN_NONE);
  EXPECT_FALSE(slider_.HoldsMouse());
  EXPECT_EQ(slider_.value(), 40);
}

// The release that follows a page, on the bar, reports the slider's key.
TEST_F(SliderTest, TheReleaseAfterAPageReportsTheSlider) {
  Press(100);
  ASSERT_TRUE(input_.keyboard().PutClick(MouseButton::kLeft, true, 100, 14));
  EXPECT_EQ(gadgets_.Input(page_.view()).key, engine::window::ButtonKey(5));
  EXPECT_EQ(slider_.value(), 60);
}

TEST_F(SliderTest, DrawsTheThumbAtItsValue) {
  skin_.gauge_box_calls.clear();
  slider_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(Body(), (base::Rect{10, 10, 102, 8}));
  // 102 pixels for 100 values: the thumb of 10 is 10 pixels long and starts
  // 51 pixels in at 50.
  EXPECT_EQ(ThumbBox(), (base::Rect{61, 10, 10, 8}));
}

TEST_F(SliderTest, TheValueStopsOneThumbShortOfTheMaximum) {
  EXPECT_FALSE(slider_.SetValue(50));
  EXPECT_TRUE(slider_.SetValue(200));
  EXPECT_EQ(slider_.value(), 90);
  // The thumb then ends on the far edge.
  slider_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(ThumbBox(), (base::Rect{101, 10, 10, 8}));
}

TEST_F(SliderTest, PageMovesAThumbsLength) {
  EXPECT_TRUE(slider_.Page(true));
  EXPECT_EQ(slider_.value(), 40);
  EXPECT_TRUE(slider_.Page(false));
  EXPECT_TRUE(slider_.Page(false));
  EXPECT_EQ(slider_.value(), 60);
}

TEST_F(SliderTest, StepMovesOneValue) {
  EXPECT_TRUE(slider_.Step(true));
  EXPECT_EQ(slider_.value(), 49);
  EXPECT_TRUE(slider_.Step(false));
  EXPECT_TRUE(slider_.Step(false));
  EXPECT_EQ(slider_.value(), 51);
}

TEST_F(SliderTest, StepAndPageStopAtTheEnds) {
  slider_.SetValue(0);
  EXPECT_FALSE(slider_.Step(true));
  EXPECT_FALSE(slider_.Page(true));
  slider_.SetValue(90);
  EXPECT_FALSE(slider_.Step(false));
  EXPECT_FALSE(slider_.Page(false));
  EXPECT_EQ(slider_.value(), 90);
}

TEST_F(SliderTest, TheThumbSizeIsHeldBetweenOneAndTheMaximum) {
  slider_.SetValue(0);
  slider_.SetThumbSize(0);
  EXPECT_TRUE(slider_.Page(false));
  EXPECT_EQ(slider_.value(), 1);

  slider_.SetThumbSize(500);
  slider_.SetValue(0);
  EXPECT_FALSE(slider_.Page(false));
  EXPECT_EQ(slider_.value(), 0);
}

// A larger thumb pulls the value back so that the thumb still ends by the
// maximum.
TEST_F(SliderTest, SetThumbSizePullsTheValueBack) {
  slider_.SetValue(90);
  slider_.SetThumbSize(20);
  EXPECT_EQ(slider_.value(), 80);
}

// A smaller maximum holds the thumb size under it, and pulls the value back;
// the thumb size asked for comes back with a larger maximum.
TEST_F(SliderTest, SetMaximumHoldsTheThumbSizeUnderIt) {
  slider_.SetMaximum(5);
  EXPECT_EQ(slider_.value(), 0);
  slider_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(ThumbBox(), (base::Rect{10, 10, 102, 8}));

  slider_.SetMaximum(100);
  EXPECT_TRUE(slider_.Page(false));
  EXPECT_EQ(slider_.value(), 10);
}

TEST_F(SliderTest, SetThumbSizeRedraws) {
  slider_.CancelRedraw();
  slider_.SetThumbSize(20);
  EXPECT_TRUE(slider_.IsToRedraw());
}

// However few pixels a thumb's values come to, it is drawn 4 long, and
// pulled back to end on the far edge.
TEST_F(SliderTest, TheThumbIsAtLeastFourPixelsLong) {
  slider_.SetMaximum(1000);
  slider_.SetThumbSize(1);
  slider_.SetValue(999);
  slider_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(ThumbBox(), (base::Rect{108, 10, 4, 8}));
}

// At 999 of 1000 the thumb is drawn pulled back over x = 108 to 111, before
// the value's pixel, 109. A press on it where it is drawn grabs it, rather
// than moving the value to the pixel pressed.
TEST_F(SliderTest, APressOnAPulledBackThumbGrabsIt) {
  slider_.SetMaximum(1000);
  slider_.SetThumbSize(1);
  slider_.SetValue(999);
  TheMouse().RecordPosition(108, 14);
  Press(108);
  EXPECT_TRUE(slider_.HoldsMouse());
  EXPECT_EQ(slider_.value(), 999);
}

// The thumb is laid out for the slider's size when it is drawn, so a slider
// resized after its value was set (a list box moving its scroll bar) draws
// it to the new size.
TEST_F(SliderTest, LaysTheThumbOutForTheSizeWhenDrawn) {
  slider_.set_width(52);
  slider_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(ThumbBox(), (base::Rect{36, 10, 5, 8}));
}

// A slider taller than it is wide runs top to bottom.
class VerticalSliderTest : public SliderTest {
 protected:
  VerticalSliderTest() {
    vertical_.SetMaximum(100);
    vertical_.SetThumbSize(10);
    vertical_.SetValue(50);
    gadgets_.Add(vertical_);
  }

  Slider vertical_{skin_, 6, base::Rect{0, 0, 8, 102}};
};

TEST_F(VerticalSliderTest, DrawsTheThumbDownTheBar) {
  vertical_.DrawIfNeeded(page_.view(), true);
  EXPECT_EQ(ThumbBox(), (base::Rect{0, 51, 8, 10}));
}

TEST_F(VerticalSliderTest, JudgesAPressByItsHeight) {
  ASSERT_TRUE(input_.keyboard().PutClick(MouseButton::kLeft, false, 4, 40));
  gadgets_.Input(page_.view());
  EXPECT_EQ(vertical_.value(), 40);

  ASSERT_TRUE(input_.keyboard().PutClick(MouseButton::kLeft, false, 4, 45));
  gadgets_.Input(page_.view());
  EXPECT_TRUE(vertical_.HoldsMouse());
  EXPECT_EQ(vertical_.value(), 40);
}

}  // namespace
}  // namespace game
