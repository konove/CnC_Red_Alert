// File: FakeWidgetSkin, a WidgetSkin for the widgets' tests that draws nothing
// and records every call, and FakeFont, fonts for the widgets it draws.

#ifndef CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_
#define CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_

#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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

// Fonts for widgets drawn with a FakeWidgetSkin.
enum class FakeFont { kSmall, kLarge };

template <>
inline constexpr bool kIsFontEnum<FakeFont> = true;

// How a FakeWidgetSkin measures text, in every font alike.
struct FakeTextMetrics {
  int char_width = 6;   // TextWidth() is this times the character count.
  int line_height = 8;  // What TextHeight() returns.
};

// A skin for tests. Draws nothing; every function but Metrics() records each
// call in `<name>_calls`, a vector of its arguments in call order (a count
// for the functions without any), mutable since the interface's functions
// are const. The queries answer simply: TextString(id) is "text <id>"
// (nullptr for kMissingText), text is measured by the FakeTextMetrics it was
// built with, Scale() is exact integer arithmetic (0 for a 0 denominator, as
// in both games), EditFlags() drops TPF_CENTER the way Red Alert's does, the
// edit default colour is palette index 4 and the gauge fill 9.
// Constant-initializable, so a test can build one before main() as the games
// build their kUiSkin.
//
// Example:
//   const FakeWidgetSkin skin({.gauge_thumb_pixels = 8,
//                              .edit_height_pad = 2,
//                              .list_out_of_range_selects_first = false});
//   CheckBox box(skin, ...);
//   box.DrawIfNeeded(view, /*forced=*/true);
//   ASSERT_EQ(skin.check_box_calls.size(), 1);
//   EXPECT_TRUE(skin.check_box_calls.back().on);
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
    int frame;
    base::Point at;
  };
  // The arguments of TextWidth(), TextHeight() and FontStyleFor(); `text` is
  // empty for the last two.
  struct FontCall {
    FontId font;
    TextPrintType flags;
    std::string text;
  };
  // The arguments of DrawButtonBox().
  struct ButtonBoxCall {
    base::Rect box;
    FontId font;
    TextPrintType flags;
    bool disabled;
    bool pressed;
  };
  // The arguments of PrintButtonText().
  struct ButtonTextCall {
    std::string text;
    base::Point at;
    FontId font;
    TextPrintType flags;
    bool disabled;
    bool pressed;
    bool on;
  };
  // The arguments of Scale().
  struct ScaleCall {
    int amount;
    int numerator;
    int denominator;
  };
  // The arguments of DrawGaugeBox().
  struct GaugeBoxCall {
    base::Rect box;
    bool raised;
  };
  // The arguments of DrawEditText().
  struct EditTextCall {
    std::string text;
    base::Point at;
    int width;
    TextColor color;
    FontId font;
    TextPrintType flags;
    bool focused;
    int max_length;
  };
  // The arguments of DrawListEntry().
  struct ListEntryCall {
    std::string text;
    base::Rect line;
    FontId font;
    TextPrintType flags;
    bool selected;
    std::vector<int> tabs;
  };
  // The arguments of PrintLabel() and PrintClipped(); `width` is -1 for
  // PrintLabel().
  struct LabelCall {
    std::string text;
    base::Point at;
    TextColor color;
    FontId font;
    TextPrintType flags;
    int width;
  };
  // The arguments of DrawCheckBox().
  struct CheckBoxCall {
    base::Rect box;
    bool on;
  };

  // Builds a skin whose Metrics() are `metrics`, by default Red Alert's, and
  // that measures text by `text`.
  explicit constexpr FakeWidgetSkin(
      const WidgetMetrics metrics = {.gauge_thumb_pixels = 4,
                                     .edit_height_pad = 1,
                                     .list_out_of_range_selects_first = true},
      const FakeTextMetrics text = {}) noexcept
      : metrics_(metrics), text_metrics_(text) {}

  [[nodiscard]] WidgetMetrics Metrics() const override { return metrics_; }

  void DrawShape(PixelView& /*view*/, const std::span<const std::byte> shapes,
                 const int frame, const int x, const int y) const override {
    shape_calls.push_back(
        {.shapes = shapes, .frame = frame, .at = base::Point{x, y}});
  }

  // Each text it returns stays valid as long as the skin, as the games' does
  // for the program.
  [[nodiscard]] const char* TextString(const int id) const override {
    text_string_calls.push_back(id);
    if (id == kMissingText) {
      return nullptr;
    }
    return texts_
        .emplace_back(
            std::make_unique<std::string>("text " + std::to_string(id)))
        ->c_str();
  }

  [[nodiscard]] int TextWidth(const FontId font, const TextPrintType flags,
                              const std::string_view text) const override {
    text_width_calls.push_back(
        {.font = font, .flags = flags, .text = std::string(text)});
    return text_metrics_.char_width * static_cast<int>(text.size());
  }

  [[nodiscard]] int TextHeight(const FontId font,
                               const TextPrintType flags) const override {
    text_height_calls.push_back({.font = font, .flags = flags, .text = {}});
    return text_metrics_.line_height;
  }

  [[nodiscard]] FontStyle FontStyleFor(
      const FontId font, const TextPrintType flags) const override {
    font_style_calls.push_back({.font = font, .flags = flags, .text = {}});
    return {};
  }

  void DrawButtonBox(PixelView& /*view*/, const base::Rect& box,
                     const FontId font, const TextPrintType flags,
                     const bool disabled, const bool pressed) const override {
    button_box_calls.push_back({.box = box,
                                .font = font,
                                .flags = flags,
                                .disabled = disabled,
                                .pressed = pressed});
  }

  void PrintButtonText(PixelView& /*view*/, const std::string_view text,
                       const base::Point at, const FontId font,
                       const TextPrintType flags, const bool disabled,
                       const bool pressed, const bool on) const override {
    button_text_calls.push_back({.text = std::string(text),
                                 .at = at,
                                 .font = font,
                                 .flags = flags,
                                 .disabled = disabled,
                                 .pressed = pressed,
                                 .on = on});
  }

  [[nodiscard]] int Scale(const int amount, const int numerator,
                          const int denominator) const override {
    scale_calls.push_back(
        {.amount = amount, .numerator = numerator, .denominator = denominator});
    return denominator == 0 ? 0 : amount * numerator / denominator;
  }

  void DrawGaugeBox(PixelView& /*view*/, const base::Rect& box,
                    const bool raised) const override {
    gauge_box_calls.push_back({.box = box, .raised = raised});
  }

  [[nodiscard]] engine::gfx::PaletteIndex GaugeFillColor() const override {
    ++gauge_fill_color_calls;
    return engine::gfx::PaletteIndex{9};
  }

  [[nodiscard]] TextPrintType EditFlags(
      const TextPrintType flags) const override {
    edit_flags_calls.push_back(flags);
    return flags & ~TextPrintType::TPF_CENTER;
  }

  [[nodiscard]] TextColor EditDefaultColor() const override {
    ++edit_default_color_calls;
    return engine::gfx::PaletteIndex{4};
  }

  void DrawEditBox(PixelView& /*view*/, const base::Rect& box) const override {
    edit_box_calls.push_back(box);
  }

  void DrawEditText(PixelView& /*view*/, const std::string_view text,
                    const base::Point at, const int width,
                    const TextColor color, const FontId font,
                    const TextPrintType flags, const bool focused,
                    const int max_length) const override {
    edit_text_calls.push_back({.text = std::string(text),
                               .at = at,
                               .width = width,
                               .color = color,
                               .font = font,
                               .flags = flags,
                               .focused = focused,
                               .max_length = max_length});
  }

  void DrawListBox(PixelView& /*view*/, const base::Rect& box) const override {
    list_box_calls.push_back(box);
  }

  void DrawListEntry(PixelView& /*view*/, const std::string_view text,
                     const base::Rect& line, const FontId font,
                     const TextPrintType flags, const bool selected,
                     const std::span<const int> tabs) const override {
    list_entry_calls.push_back(
        {.text = std::string(text),
         .line = line,
         .font = font,
         .flags = flags,
         .selected = selected,
         .tabs = std::vector<int>(tabs.begin(), tabs.end())});
  }

  void PrintLabel(PixelView& /*view*/, const std::string_view text,
                  const base::Point at, const TextColor color,
                  const FontId font, const TextPrintType flags) const override {
    label_calls.push_back({.text = std::string(text),
                           .at = at,
                           .color = color,
                           .font = font,
                           .flags = flags,
                           .width = -1});
  }

  void PrintClipped(PixelView& /*view*/, const std::string_view text,
                    const base::Point at, const TextColor color,
                    const FontId font, const TextPrintType flags,
                    const int width) const override {
    clipped_calls.push_back({.text = std::string(text),
                             .at = at,
                             .color = color,
                             .font = font,
                             .flags = flags,
                             .width = width});
  }

  void DrawCheckBox(PixelView& /*view*/, const base::Rect& box,
                    const bool on) const override {
    check_box_calls.push_back({.box = box, .on = on});
  }

  mutable std::vector<ShapeCall> shape_calls;
  mutable std::vector<int> text_string_calls;  // The ids asked for.
  mutable std::vector<FontCall> text_width_calls;
  mutable std::vector<FontCall> text_height_calls;
  mutable std::vector<FontCall> font_style_calls;
  mutable std::vector<ButtonBoxCall> button_box_calls;
  mutable std::vector<ButtonTextCall> button_text_calls;
  mutable std::vector<ScaleCall> scale_calls;
  mutable std::vector<GaugeBoxCall> gauge_box_calls;
  mutable int gauge_fill_color_calls = 0;
  mutable std::vector<TextPrintType> edit_flags_calls;
  mutable int edit_default_color_calls = 0;
  mutable std::vector<base::Rect> edit_box_calls;
  mutable std::vector<EditTextCall> edit_text_calls;
  mutable std::vector<base::Rect> list_box_calls;
  mutable std::vector<ListEntryCall> list_entry_calls;
  mutable std::vector<LabelCall> label_calls;
  mutable std::vector<LabelCall> clipped_calls;
  mutable std::vector<CheckBoxCall> check_box_calls;

 private:
  WidgetMetrics metrics_;
  FakeTextMetrics text_metrics_;
  // The texts TextString() returned, each in its own allocation so that a
  // pointer to one survives the vector growing.
  mutable std::vector<std::unique_ptr<std::string>> texts_;
};
#ifdef __clang__
#pragma clang diagnostic pop
#endif

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_FAKE_WIDGET_SKIN_H_
