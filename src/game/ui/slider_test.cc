// Tests for SliderClass: where a press grabs the thumb or pages towards it.

#include "game/ui/slider.h"

#include <cstddef>
#include <span>

#include "base/installed.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget_list.h"
#include "game/ui/input.h"
#include "gtest/gtest.h"

namespace game {

// Scales exactly and records the last sunken box (the bar) and the last
// raised one (the thumb) it was asked to draw. Outside the anonymous
// namespace: with internal linkage, clang reports Draw_Shape(), which only
// the WidgetSkin concept names, as never emitted.
struct SliderTestSkin {
  static constexpr int kGaugeThumbPixels = 4;
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline base::Rect body{};
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline base::Rect thumb{};
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static int Scale(const int amount, const int numerator,
                   const int denominator) {
    return amount * numerator / denominator;
  }
  static void Draw_Gauge_Box(PixelView& /*view*/, const int x, const int y,
                             const int width, const int height,
                             const bool raised) {
    (raised ? thumb : body) = base::Rect{x, y, width, height};
  }
  static engine::gfx::PaletteIndex Gauge_Fill_Color() {
    return engine::gfx::PaletteIndex{9};
  }
};

namespace {

using engine::window::MouseButton;

// A horizontal slider 102 pixels long from x = 10, running from 0 to 100 with
// a thumb of 10, at 50: the thumb is drawn over x = 61 to 70.
class SliderTest : public testing::Test {
 protected:
  SliderTest() {
    slider_.SetMaximum(100);
    slider_.Set_Thumb_Size(10);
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
  SliderClass<SliderTestSkin> slider_{5, base::Rect{10, 10, 102, 8},
                                      SliderStyle::kSunkenBar};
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
