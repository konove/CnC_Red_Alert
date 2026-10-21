// Tests for Slider: where a press grabs the thumb or pages towards it.

#include "game/ui/slider.h"

#include "base/installed.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/gauge_test_util.h"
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

  Input input_{48, 48};
  base::Installed<Input>::Scope input_scope_{input_};
  PixelBuffer page_{128, 64};
  Slider<GaugeTestSkin> slider_{5, base::Rect{10, 10, 102, 8}};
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

}  // namespace
}  // namespace game
