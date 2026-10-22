// File: FakeWidgetSkin, a WidgetSkin for the widgets' tests that draws nothing
// and records what it was asked to draw, and FakeFont, the fonts it measures.

#ifndef CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_
#define CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "absl/base/attributes.h"
#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/font_id.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"

namespace game {

// Fonts for widgets drawn with a FakeWidgetSkin. kNone is what the records
// hold before the first call.
enum class FakeFont { kNone, kSmall, kLarge };

template <>
inline constexpr bool kIsFontEnum<FakeFont> = true;

// A skin for tests. Draws nothing; every function but Metrics() counts its
// calls in `<name>_calls` and keeps its last arguments in `last_<name>`, both
// mutable since the interface's functions are const. The queries answer
// simply: TextString(id) is "text <id>" (nullptr for kMissingText), every
// character is 6 pixels wide and a line 8 high, Scale() is exact,
// EditFlags() drops TPF_CENTER the way Red Alert's does, the edit default
// colour is palette index 4 and the gauge fill 9. Constant-initializable, so
// a test can build one before main() as the games build their kUiSkin.
//
// Example:
//   const FakeWidgetSkin skin({.gauge_thumb_pixels = 8,
//                              .edit_height_pad = 2,
//                              .list_out_of_range_selects_first = false});
//   CheckBox box(skin, ...);
//   box.DrawIfNeeded(view, /*forced=*/true);
//   EXPECT_EQ(skin.check_box_calls, 1);
//
// All inline, so its vtable has no home either; see WidgetSkin.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wweak-vtables"
#endif
class FakeWidgetSkin final : public WidgetSkin {
 public:
  // The text id TextString() has no text for.
  static constexpr int kMissingText = 999;

  // The arguments of DrawShape().
  struct ShapeCall {
    std::span<const std::byte> shapes;
    int frame = 0;
    base::Point at;
  };
  // The arguments of TextWidth(), TextHeight() and FontStyleFor(); `text` is
  // empty for the last two.
  struct FontCall {
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    std::string text;
  };
  // The arguments of DrawButtonBox().
  struct ButtonBoxCall {
    base::Rect box;
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    bool disabled = false;
    bool pressed = false;
  };
  // The arguments of PrintButtonText().
  struct ButtonTextCall {
    std::string text;
    base::Point at;
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    bool disabled = false;
    bool pressed = false;
    bool on = false;
  };
  // The arguments of Scale().
  struct ScaleCall {
    int amount = 0;
    int numerator = 0;
    int denominator = 0;
  };
  // The arguments of DrawGaugeBox().
  struct GaugeBoxCall {
    base::Rect box;
    bool raised = false;
  };
  // The arguments of DrawEditText().
  struct EditTextCall {
    std::string text;
    base::Point at;
    int width = 0;
    TextColor color;
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    bool focused = false;
    int max_length = 0;
  };
  // The arguments of DrawListEntry().
  struct ListEntryCall {
    std::string text;
    base::Rect line;
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    bool selected = false;
    std::vector<int> tabs;
  };
  // The arguments of PrintLabel() and PrintClipped(); `width` is -1 for
  // PrintLabel().
  struct LabelCall {
    std::string text;
    base::Point at;
    TextColor color;
    FontId font = FakeFont::kNone;
    TextPrintType flags = TextPrintType::TPF_NONE;
    int width = -1;
  };
  // The arguments of DrawCheckBox().
  struct CheckBoxCall {
    base::Rect box;
    bool on = false;
  };

  // Builds a skin whose Metrics() are `metrics`, by default Red Alert's.
  explicit constexpr FakeWidgetSkin(
      const WidgetMetrics metrics = {.gauge_thumb_pixels = 4,
                                     .edit_height_pad = 1,
                                     .list_out_of_range_selects_first =
                                         true}) noexcept
      : metrics_(metrics) {}

  [[nodiscard]] WidgetMetrics Metrics() const override { return metrics_; }

  void DrawShape(PixelView& /*view*/, const std::span<const std::byte> shapes,
                 const int frame, const int x, const int y) const override {
    ++shape_calls;
    last_shape = {.shapes = shapes, .frame = frame, .at = base::Point{x, y}};
  }

  [[nodiscard]] const char* TextString(const int id) const
      ABSL_ATTRIBUTE_LIFETIME_BOUND override {
    ++text_string_calls;
    last_text_string = id;
    if (id == kMissingText) {
      return nullptr;
    }
    text_string_result_ = "text " + std::to_string(id);
    return text_string_result_.c_str();
  }

  [[nodiscard]] int TextWidth(const FontId font, const TextPrintType flags,
                              const std::string_view text) const override {
    ++text_width_calls;
    last_text_width = {.font = font, .flags = flags, .text = std::string(text)};
    return 6 * static_cast<int>(text.size());
  }

  [[nodiscard]] int TextHeight(const FontId font,
                               const TextPrintType flags) const override {
    ++text_height_calls;
    last_text_height = {.font = font, .flags = flags, .text = {}};
    return 8;
  }

  [[nodiscard]] FontStyle FontStyleFor(
      const FontId font, const TextPrintType flags) const override {
    ++font_style_calls;
    last_font_style = {.font = font, .flags = flags, .text = {}};
    return {};
  }

  void DrawButtonBox(PixelView& /*view*/, const base::Rect& box,
                     const FontId font, const TextPrintType flags,
                     const bool disabled, const bool pressed) const override {
    ++button_box_calls;
    last_button_box = {.box = box,
                       .font = font,
                       .flags = flags,
                       .disabled = disabled,
                       .pressed = pressed};
  }

  void PrintButtonText(PixelView& /*view*/, const std::string_view text,
                       const base::Point at, const FontId font,
                       const TextPrintType flags, const bool disabled,
                       const bool pressed, const bool on) const override {
    ++button_text_calls;
    last_button_text = {.text = std::string(text),
                        .at = at,
                        .font = font,
                        .flags = flags,
                        .disabled = disabled,
                        .pressed = pressed,
                        .on = on};
  }

  [[nodiscard]] int Scale(const int amount, const int numerator,
                          const int denominator) const override {
    ++scale_calls;
    last_scale = {
        .amount = amount, .numerator = numerator, .denominator = denominator};
    return amount * numerator / denominator;
  }

  void DrawGaugeBox(PixelView& /*view*/, const base::Rect& box,
                    const bool raised) const override {
    ++gauge_box_calls;
    last_gauge_box = {.box = box, .raised = raised};
  }

  [[nodiscard]] engine::gfx::PaletteIndex GaugeFillColor() const override {
    return engine::gfx::PaletteIndex{9};
  }

  [[nodiscard]] TextPrintType EditFlags(
      const TextPrintType flags) const override {
    return flags & ~TextPrintType::TPF_CENTER;
  }

  [[nodiscard]] TextColor EditDefaultColor() const override {
    return engine::gfx::PaletteIndex{4};
  }

  void DrawEditBox(PixelView& /*view*/, const base::Rect& box) const override {
    ++edit_box_calls;
    last_edit_box = box;
  }

  void DrawEditText(PixelView& /*view*/, const std::string_view text,
                    const base::Point at, const int width,
                    const TextColor color, const FontId font,
                    const TextPrintType flags, const bool focused,
                    const int max_length) const override {
    ++edit_text_calls;
    last_edit_text = {.text = std::string(text),
                      .at = at,
                      .width = width,
                      .color = color,
                      .font = font,
                      .flags = flags,
                      .focused = focused,
                      .max_length = max_length};
  }

  void DrawListBox(PixelView& /*view*/, const base::Rect& box) const override {
    ++list_box_calls;
    last_list_box = box;
  }

  void DrawListEntry(PixelView& /*view*/, const std::string_view text,
                     const base::Rect& line, const FontId font,
                     const TextPrintType flags, const bool selected,
                     const std::span<const int> tabs) const override {
    ++list_entry_calls;
    last_list_entry = {.text = std::string(text),
                       .line = line,
                       .font = font,
                       .flags = flags,
                       .selected = selected,
                       .tabs = std::vector<int>(tabs.begin(), tabs.end())};
  }

  void PrintLabel(PixelView& /*view*/, const std::string_view text,
                  const base::Point at, const TextColor color,
                  const FontId font, const TextPrintType flags) const override {
    ++label_calls;
    last_label = {.text = std::string(text),
                  .at = at,
                  .color = color,
                  .font = font,
                  .flags = flags,
                  .width = -1};
  }

  void PrintClipped(PixelView& /*view*/, const std::string_view text,
                    const base::Point at, const TextColor color,
                    const FontId font, const TextPrintType flags,
                    const int width) const override {
    ++clipped_calls;
    last_clipped = {.text = std::string(text),
                    .at = at,
                    .color = color,
                    .font = font,
                    .flags = flags,
                    .width = width};
  }

  void DrawCheckBox(PixelView& /*view*/, const base::Rect& box,
                    const bool on) const override {
    ++check_box_calls;
    last_check_box = {.box = box, .on = on};
  }

  mutable int shape_calls = 0;
  mutable ShapeCall last_shape;
  mutable int text_string_calls = 0;
  mutable int last_text_string = 0;
  mutable int text_width_calls = 0;
  mutable FontCall last_text_width;
  mutable int text_height_calls = 0;
  mutable FontCall last_text_height;
  mutable int font_style_calls = 0;
  mutable FontCall last_font_style;
  mutable int button_box_calls = 0;
  mutable ButtonBoxCall last_button_box;
  mutable int button_text_calls = 0;
  mutable ButtonTextCall last_button_text;
  mutable int scale_calls = 0;
  mutable ScaleCall last_scale;
  mutable int gauge_box_calls = 0;
  mutable GaugeBoxCall last_gauge_box;
  mutable int edit_box_calls = 0;
  mutable base::Rect last_edit_box;
  mutable int edit_text_calls = 0;
  mutable EditTextCall last_edit_text;
  mutable int list_box_calls = 0;
  mutable base::Rect last_list_box;
  mutable int list_entry_calls = 0;
  mutable ListEntryCall last_list_entry;
  mutable int label_calls = 0;
  mutable LabelCall last_label;
  mutable int clipped_calls = 0;
  mutable LabelCall last_clipped;
  mutable int check_box_calls = 0;
  mutable CheckBoxCall last_check_box;

 private:
  WidgetMetrics metrics_;
  mutable std::string text_string_result_;  // What TextString() points into.
};
#ifdef __clang__
#pragma clang diagnostic pop
#endif

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_
