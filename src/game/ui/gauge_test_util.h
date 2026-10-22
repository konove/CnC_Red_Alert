// File: GaugeTestSkin, a StaticWidgetSkin for the tests of Gauge and Slider.

#ifndef CNC_RED_ALERT_GAME_UI_GAUGE_TEST_UTIL_H_
#define CNC_RED_ALERT_GAME_UI_GAUGE_TEST_UTIL_H_

#include <cstddef>
#include <span>

#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"

namespace game {

// Scales exactly, fills with colour 9, draws no boxes, but records the last
// sunken box (a body) and the last raised one (a thumb) it was asked to draw.
// Not in an anonymous namespace: with internal linkage, clang reports
// Draw_Shape(), which only the StaticWidgetSkin concept names, as never
// emitted.
struct GaugeTestSkin {
  static constexpr int kGaugeThumbPixels = 4;
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline base::Rect body{};
  // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
  static inline base::Rect thumb{};
  static void Draw_Shape(PixelView& /*view*/, std::span<const std::byte> /*s*/,
                         int /*frame*/, int /*x*/, int /*y*/) {}
  static int Gauge_Scale(const int amount, const int numerator,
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

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_GAUGE_TEST_UTIL_H_
