// Tests for GaugeClass and TriColorGaugeClass: where they draw their fill
// and thumb.

#include "game/ui/gauge.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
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
constexpr int kPageWidth = 64;
constexpr int kPageHeight = 64;

class GaugeTest : public testing::Test {
 protected:
  std::vector<uint8_t> pixels_ =
      std::vector<uint8_t>(std::size_t{kPageWidth} * kPageHeight, 0);
  PixelBuffer page_{kPageWidth, kPageHeight, pixels_};
  PixelView view_{&page_, 0, 0, kPageWidth, kPageHeight};
};

TEST_F(GaugeTest, VerticalThumbStartsAtTheValueWhateverTheLeftEdge) {
  // Right of its own top: x() = 50 > y() = 10.
  GaugeClass<GaugeTestSkin> gauge(kId, base::Rect{50, 10, 8, 40});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(GaugeTestSkin::thumb, (base::Rect{50, 10, 8, 4}));
}

TEST_F(GaugeTest, TriColorGaugeAtZeroLeavesItsEdgeAlone) {
  TriColorGaugeClass<GaugeTestSkin> gauge(kId, base::Rect{10, 10, 40, 8});
  gauge.DrawIfNeeded(view_, /*forced=*/true);
  EXPECT_EQ(view_.GetPixel(10, 11), engine::gfx::PaletteIndex{0});
  EXPECT_EQ(view_.GetPixel(11, 11), engine::gfx::PaletteIndex{0});
}

}  // namespace
}  // namespace game
