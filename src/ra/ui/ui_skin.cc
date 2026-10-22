#include "ra/ui/ui_skin.h"

#include <cstddef>
#include <span>
#include <string_view>
#include <type_traits>
#include <utility>

#include "base/fixed.h"
#include "base/flags.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/gfx/shape.h"
#include "game/ui/font_id.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_color.h"
#include "game/ui/widget_skin.h"
#include "ra/assets/compat.h"
#include "ra/assets/shape_draw.h"
#include "ra/core/config.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"

namespace ra {

void UiSkin::Draw_Shape(PixelView& view, std::span<const std::byte> shapes,
                        const int frame, const int x, const int y) {
  CC_Draw_Shape(view, shapes, frame, x, y, WINDOW_MAIN,
                engine::gfx::ShapeFlags::kNone);
}

const char* UiSkin::Text_String(const int id) { return ra::TextString(id); }

int UiSkin::Text_Width(const Font font, const PrintFlags flags,
                       const std::string_view text) {
  return StringPixelWidth(TextFontStyle(font, flags), text);
}

int UiSkin::Text_Height(const Font font, const PrintFlags flags) {
  return FontLineHeight(TextFontStyle(font, flags));
}

void UiSkin::Draw_Button_Box(PixelView& view, const int x, const int y,
                             const int width, const int height, Font /*font*/,
                             PrintFlags /*flags*/, const bool disabled,
                             const bool pressed) {
  const BoxStyleEnum style = [&] {
    if (disabled) {
      return config::kWolapiEnabled ? BOXSTYLE_BOX : BOXSTYLE_DIS_RAISED;
    }
    return pressed ? BOXSTYLE_DOWN : BOXSTYLE_RAISED;
  }();
  Draw_Box(view, x, y, width, height, style, true);
}

void UiSkin::Print_Button_Text(PixelView& view, const std::string_view text,
                               const int x, const int y, const Font font,
                               const PrintFlags flags, const bool disabled,
                               const bool pressed, const bool on) {
  const TextPrintType state = [&] {
    if (disabled) {
      return static_cast<TextPrintType>(0);
    }
    return pressed || on ? TPF_USE_GRAD_PAL | TPF_BRIGHT_COLOR
                         : TPF_USE_GRAD_PAL | TPF_MEDIUM_COLOR;
  }();
  TextPrinter(view, {Get_Color_Scheme(), game::kTransparentBlack, font,
                     flags | state | TPF_CENTER})
      .Print(text, {x, y});
}

int UiSkin::Gauge_Scale(const int amount, const int numerator,
                        const int denominator) {
  return amount * Fixed(numerator, denominator);
}

void UiSkin::Draw_Gauge_Box(PixelView& view, const int x, const int y,
                            const int width, const int height,
                            const bool raised) {
  Draw_Box(view, x, y, width, height, raised ? BOXSTYLE_RAISED : BOXSTYLE_DOWN,
           true);
}

engine::gfx::PaletteIndex UiSkin::Gauge_Fill_Color() {
  return engine::gfx::PaletteIndex{Get_Color_Scheme()->Bright};
}

FontStyle UiSkin::Font_Style_For(const Font font, const PrintFlags flags) {
  return TextFontStyle(font, flags);
}

UiSkin::PrintFlags UiSkin::Edit_Flags(const PrintFlags flags) {
  return flags & ~TPF_CENTER;
}

UiSkin::TextColor UiSkin::Edit_Default_Color() { return Get_Color_Scheme(); }

void UiSkin::Draw_Edit_Box(PixelView& view, const int x, const int y,
                           const int width, const int height) {
  Draw_Box(view, x, y, width, height, BOXSTYLE_BOX, true);
}

void UiSkin::Draw_Edit_Text(PixelView& view, const std::string_view text,
                            const int x, const int y, const int width,
                            TextColor color, const Font font,
                            const PrintFlags flags, const bool focused,
                            const int max_length) {
  const TextPrintType state =
      focused ? TPF_BRIGHT_COLOR : static_cast<TextPrintType>(0);

  const TextPrinter printer(
      view, {color, game::kTransparentBlack, font, flags | state});
  printer.PrintClipped(text, {x + 1, y + 1}, width - 2);

  const FontStyle style = TextFontStyle(font, flags | state);
  if (focused && std::cmp_less(text.size(), max_length) &&
      StringPixelWidth(style, text) + StringPixelWidth(style, "_") <
          width - 2) {
    printer.PrintClipped("_", {x + 1 + StringPixelWidth(style, text), y + 1},
                         -1);
  }
}

void UiSkin::Draw_List_Box(PixelView& view, const int x, const int y,
                           const int width, const int height) {
  Draw_Box(view, x, y, width, height, BOXSTYLE_BOX, true);
}

void UiSkin::Draw_List_Entry(PixelView& view, const std::string_view text,
                             const int x, const int y, const int width,
                             const int line_height, const Font font,
                             PrintFlags flags, const bool selected,
                             std::span<const int> tabs) {
  RemapControlType* scheme = Get_Color_Scheme();
  if (selected) {
    flags = flags | TPF_BRIGHT_COLOR;
    view.FillRect(base::Rect{x, y, width, line_height}, scheme->Shadow);
  } else if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
    flags = flags | TPF_MEDIUM_COLOR;
  }
  TextPrinter(view, {scheme, game::kTransparentBlack, font, flags})
      .PrintClipped(text, {x, y}, width, tabs);
}

void UiSkin::Print_Label(PixelView& view, const std::string_view text,
                         const int x, const int y, TextColor color,
                         const Font font, const PrintFlags style) {
  TextPrinter(view, {color, game::kTransparentBlack, font, style})
      .Print(text, {x, y});
}

void UiSkin::Print_Clipped(PixelView& view, const std::string_view text,
                           const int x, const int y, TextColor color,
                           const Font font, const PrintFlags style,
                           const int width) {
  TextPrinter(view, {color, game::kTransparentBlack, font, style})
      .PrintClipped(text, {x, y}, width);
}

void UiSkin::Draw_Check_Box(PixelView& view, const int x, const int y,
                            const int width, const int height, const bool on) {
  Draw_Box(view, x, y, width, height, BOXSTYLE_DOWN, false);
  view.FillRect(base::Rect{x + 1, y + 1, width - 2, height - 2}, DKGREY);
  if (on) {
    view.FillRect(base::Rect{x + 1, y + 1, width - 2, height - 2},
                  game::kLightGreen);
  }
}

static_assert(std::is_trivially_destructible_v<UiSkin>,
              "kUiSkin must be constant-initialized");
static_assert(game::WidgetSkin::kTextNone == TXT_NONE);

game::WidgetMetrics UiSkin::Metrics() const {
  return {.gauge_thumb_pixels = kGaugeThumbPixels,
          .edit_height_pad = kEditHeightPad,
          .list_out_of_range_selects_first = kListOutOfRangeSelectsFirst};
}

void UiSkin::DrawShape(PixelView& view, const std::span<const std::byte> shapes,
                       const int frame, const int x, const int y) const {
  Draw_Shape(view, shapes, frame, x, y);
}

const char* UiSkin::TextString(const int id) const { return Text_String(id); }

int UiSkin::TextWidth(const game::FontId font, const TextPrintType flags,
                      const std::string_view text) const {
  return Text_Width(font.As<FontType>(), flags, text);
}

int UiSkin::TextHeight(const game::FontId font,
                       const TextPrintType flags) const {
  return Text_Height(font.As<FontType>(), flags);
}

FontStyle UiSkin::FontStyleFor(const game::FontId font,
                               const TextPrintType flags) const {
  return Font_Style_For(font.As<FontType>(), flags);
}

void UiSkin::DrawButtonBox(PixelView& view, const base::Rect& box,
                           const game::FontId font, const TextPrintType flags,
                           const bool disabled, const bool pressed) const {
  Draw_Button_Box(view, box.x(), box.y(), box.width(), box.height(),
                  font.As<FontType>(), flags, disabled, pressed);
}

void UiSkin::PrintButtonText(PixelView& view, const std::string_view text,
                             const base::Point at, const game::FontId font,
                             const TextPrintType flags, const bool disabled,
                             const bool pressed, const bool on) const {
  Print_Button_Text(view, text, at.x(), at.y(), font.As<FontType>(), flags,
                    disabled, pressed, on);
}

int UiSkin::Scale(const int amount, const int numerator,
                  const int denominator) const {
  return Gauge_Scale(amount, numerator, denominator);
}

void UiSkin::DrawGaugeBox(PixelView& view, const base::Rect& box,
                          const bool raised) const {
  Draw_Gauge_Box(view, box.x(), box.y(), box.width(), box.height(), raised);
}

engine::gfx::PaletteIndex UiSkin::GaugeFillColor() const {
  return Gauge_Fill_Color();
}

TextPrintType UiSkin::EditFlags(const TextPrintType flags) const {
  return Edit_Flags(flags);
}

game::TextColor UiSkin::EditDefaultColor() const {
  return Edit_Default_Color();
}

void UiSkin::DrawEditBox(PixelView& view, const base::Rect& box) const {
  Draw_Edit_Box(view, box.x(), box.y(), box.width(), box.height());
}

void UiSkin::DrawEditText(PixelView& view, const std::string_view text,
                          const base::Point at, const int width,
                          const game::TextColor color, const game::FontId font,
                          const TextPrintType flags, const bool focused,
                          const int max_length) const {
  Draw_Edit_Text(view, text, at.x(), at.y(), width, &game::SchemeOf(color),
                 font.As<FontType>(), flags, focused, max_length);
}

void UiSkin::DrawListBox(PixelView& view, const base::Rect& box) const {
  Draw_List_Box(view, box.x(), box.y(), box.width(), box.height());
}

void UiSkin::DrawListEntry(PixelView& view, const std::string_view text,
                           const base::Rect& line, const game::FontId font,
                           const TextPrintType flags, const bool selected,
                           const std::span<const int> tabs) const {
  Draw_List_Entry(view, text, line.x(), line.y(), line.width(), line.height(),
                  font.As<FontType>(), flags, selected, tabs);
}

void UiSkin::PrintLabel(PixelView& view, const std::string_view text,
                        const base::Point at, const game::TextColor color,
                        const game::FontId font,
                        const TextPrintType flags) const {
  Print_Label(view, text, at.x(), at.y(), &game::SchemeOf(color),
              font.As<FontType>(), flags);
}

void UiSkin::PrintClipped(PixelView& view, const std::string_view text,
                          const base::Point at, const game::TextColor color,
                          const game::FontId font, const TextPrintType flags,
                          const int width) const {
  Print_Clipped(view, text, at.x(), at.y(), &game::SchemeOf(color),
                font.As<FontType>(), flags, width);
}

void UiSkin::DrawCheckBox(PixelView& view, const base::Rect& box,
                          const bool on) const {
  Draw_Check_Box(view, box.x(), box.y(), box.width(), box.height(), on);
}

}  // namespace ra
