// Tests for Gauge and TriColorGauge: where they draw their fill and thumb.

#include "game/ui/gauge.h"

#include <cstddef>
#include <span>

#include "base/installed.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "gtest/gtest.h"

namespace game {

// Scales exactly, fills with colour 9, draws no boxes, but records the last
// raised box (a thumb) it was asked to draw.
// Outside the anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the WidgetSkin concept names, as never emitted.
struct GaugeTestSkin {
  static constexpr int kGaugeThumbPixels = 4;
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
    if (raised) {
      thumb = base::Rect{x, y, width, height};
    }
  }
  static engine::gfx::PaletteIndex Gauge_Fill_Color() {
    return engine::gfx::PaletteIndex{9};
  }
};

namespace {

constexpr int kId = 3;

// Exposes Action(), which GadgetList::Input() calls.
class TestGauge : public Gauge<GaugeTestSkin> {
 public:
  // A horizontal bar 100 pixels long inside its border, from x = 11 to 110,
  // running from 0 to 100.
  TestGauge() : Gauge(kId, base::Rect{10, 10, 102, 8}) { SetMaximum(100); }
  using Gauge::Action;
};

class GaugeTest : public testing::Test {
 protected:
  PixelBuffer page_{64, 64};
  PixelView& view_ = page_.view();
};

TEST_F(GaugeTest, VerticalThumbStartsAtTheValueWhateverTheLeftEdge) {
  // Right of its own top: x() = 50 > y() = 10.
  Gauge<GaugeTestSkin> gauge(kId, base::Rect{50, 10, 8, 40});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(GaugeTestSkin::thumb, (base::Rect{50, 10, 8, 4}));
}

TEST_F(GaugeTest, TriColorGaugeAtZeroLeavesItsEdgeAlone) {
  TriColorGauge<GaugeTestSkin> gauge(kId, base::Rect{10, 10, 40, 8});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(10, 11), engine::gfx::PaletteIndex{0});
  EXPECT_EQ(view_.GetPixel(11, 11), engine::gfx::PaletteIndex{0});
}

// With both limits at 0, the red and yellow bands end on the bar's edge;
// only the green band is drawn, from the first pixel inside.
TEST_F(GaugeTest, TriColorBandsThatCoverNoPixelLeaveTheEdgeAlone) {
  TriColorGauge<GaugeTestSkin> gauge(kId, base::Rect{10, 10, 40, 8});
  gauge.SetValue(100);
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(10, 11), engine::gfx::PaletteIndex{0});
  EXPECT_EQ(view_.GetPixel(11, 11), kGreen);
}

// A press is placed where it happened: by the time the list reads it, the
// mouse may have moved on.
TEST_F(GaugeTest, PressSetsTheValueWhereThePressHappened) {
  Input input{48, 48};
  const base::Installed<Input>::Scope input_scope{input};
  TestGauge gauge;
  TheMouse().RecordPosition(80, 12);
  engine::window::KeyNumber key = engine::window::KN_NONE;
  gauge.Action(Gadget::InputFlags::kLeftPress, key, base::Point{30, 12});
  EXPECT_EQ(gauge.value(), 19);
}

}  // namespace
}  // namespace game
