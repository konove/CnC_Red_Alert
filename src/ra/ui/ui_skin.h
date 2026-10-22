// File: UiSkin, how Red Alert draws the shared widgets.

#ifndef CNC_RED_ALERT_RA_UI_UI_SKIN_H_
#define CNC_RED_ALERT_RA_UI_UI_SKIN_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/font_id.h"
#include "game/ui/text_color.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

// The drawing the shared widgets leave to the game: the WidgetSkin overrides
// the widgets call through kUiSkin and, until every widget has moved onto the
// interface, the static functions the widget templates call. The overrides
// forward to the static functions.
class UiSkin final : public game::WidgetSkin {
 public:
  // What a text widget's colour is: a remap scheme.
  using TextColor = const RemapControlType*;
  using Font = FontType;
  using PrintFlags = TextPrintType;  // Style flags only.

  // kUiSkin as a WidgetSkin, for the widget templates not yet moved onto the
  // interface that build widgets which have (ListBox, for its scroll arrows).
  static const game::WidgetSkin& Instance();

  // Draws frame `frame` of `shapes` at (x, y) in the main window.
  static void Draw_Shape(PixelView& view, std::span<const std::byte> shapes,
                         int frame, int x, int y);

  // Looks up text number `id`.
  static const char* Text_String(int id);

  // The width of `text` and the line height in `font` with `flags`.
  static int Text_Width(Font font, PrintFlags flags, std::string_view text);
  static int Text_Height(Font font, PrintFlags flags);

  // Draws a text button's box and its caption centered at x, in its state.
  static void Draw_Button_Box(PixelView& view, int x, int y, int width,
                              int height, Font font, PrintFlags flags,
                              bool disabled, bool pressed);
  static void Print_Button_Text(PixelView& view, std::string_view text, int x,
                                int y, Font font, PrintFlags flags,
                                bool disabled, bool pressed, bool on);

  // A gauge's thumb width for hit tests, in pixels (the thumb drawn is 4).
  static constexpr int kGaugeThumbPixels = 4;

  // `amount` scaled by numerator/denominator in the game's gauge
  // fixed-point arithmetic.
  static int Gauge_Scale(int amount, int numerator, int denominator);

  // Draws a gauge's body (sunken) or thumb (raised).
  static void Draw_Gauge_Box(PixelView& view, int x, int y, int width,
                             int height, bool raised);

  // The colour a gauge fills up to its value with.
  static engine::gfx::PaletteIndex Gauge_Fill_Color();

  // The font style `font` and `flags` select.
  static FontStyle Font_Style_For(Font font, PrintFlags flags);

  // An edit field's height above its font's tallest glyph.
  static constexpr int kEditHeightPad = 1;

  // The flags and colour an edit field draws its text with.
  static PrintFlags Edit_Flags(PrintFlags flags);
  static TextColor Edit_Default_Color();

  // Draws an edit field's box, and its text with the cursor after it while
  // it has the focus and room for another character.
  static void Draw_Edit_Box(PixelView& view, int x, int y, int width,
                            int height);
  static void Draw_Edit_Text(PixelView& view, std::string_view text, int x,
                             int y, int width, TextColor color, Font font,
                             PrintFlags flags, bool focused, int max_length);

  // Whether selecting a line past either end of a list selects its first
  // line (else the selection stays).
  static constexpr bool kListOutOfRangeSelectsFirst = true;

  // Draws a list box's frame, and one of its lines `line_height` high,
  // highlighted when `selected`.
  static void Draw_List_Box(PixelView& view, int x, int y, int width,
                            int height);
  static void Draw_List_Entry(PixelView& view, std::string_view text, int x,
                              int y, int width, int line_height, Font font,
                              PrintFlags flags, bool selected,
                              std::span<const int> tabs);
  // The tab stops, in pixels, of the scenario editor's lists of a name and
  // the details after it (trigger types, trigger events and actions, team
  // missions).
  static constexpr std::array<int, 2> kEditorListTabStops = {13, 40};

  // Prints a text label, unclipped or clipped to `width` pixels.
  static void Print_Label(PixelView& view, std::string_view text, int x, int y,
                          TextColor color, Font font, PrintFlags style);
  static void Print_Clipped(PixelView& view, std::string_view text, int x,
                            int y, TextColor color, Font font, PrintFlags style,
                            int width);

  // game::WidgetSkin, forwarding to the static functions above (DrawCheckBox
  // draws itself).
  [[nodiscard]] game::WidgetMetrics Metrics() const override;
  void DrawShape(PixelView& view, std::span<const std::byte> shapes, int frame,
                 int x, int y) const override;
  [[nodiscard]] const char* TextString(int id) const override;
  [[nodiscard]] int TextWidth(game::FontId font, TextPrintType flags,
                              std::string_view text) const override;
  [[nodiscard]] int TextHeight(game::FontId font,
                               TextPrintType flags) const override;
  [[nodiscard]] FontStyle FontStyleFor(game::FontId font,
                                       TextPrintType flags) const override;
  void DrawButtonBox(PixelView& view, const base::Rect& box, game::FontId font,
                     TextPrintType flags, bool disabled,
                     bool pressed) const override;
  void PrintButtonText(PixelView& view, std::string_view text, base::Point at,
                       game::FontId font, TextPrintType flags, bool disabled,
                       bool pressed, bool on) const override;
  [[nodiscard]] int Scale(int amount, int numerator,
                          int denominator) const override;
  void DrawGaugeBox(PixelView& view, const base::Rect& box,
                    bool raised) const override;
  [[nodiscard]] engine::gfx::PaletteIndex GaugeFillColor() const override;
  [[nodiscard]] TextPrintType EditFlags(TextPrintType flags) const override;
  [[nodiscard]] game::TextColor EditDefaultColor() const override;
  void DrawEditBox(PixelView& view, const base::Rect& box) const override;
  void DrawEditText(PixelView& view, std::string_view text, base::Point at,
                    int width, game::TextColor color, game::FontId font,
                    TextPrintType flags, bool focused,
                    int max_length) const override;
  void DrawListBox(PixelView& view, const base::Rect& box) const override;
  void DrawListEntry(PixelView& view, std::string_view text,
                     const base::Rect& line, game::FontId font,
                     TextPrintType flags, bool selected,
                     std::span<const int> tabs) const override;
  void PrintLabel(PixelView& view, std::string_view text, base::Point at,
                  game::TextColor color, game::FontId font,
                  TextPrintType flags) const override;
  void PrintClipped(PixelView& view, std::string_view text, base::Point at,
                    game::TextColor color, game::FontId font,
                    TextPrintType flags, int width) const override;
  void DrawCheckBox(PixelView& view, const base::Rect& box,
                    bool on) const override;
};

// The skin every widget the game builds draws through.
inline constexpr UiSkin kUiSkin{};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_UI_SKIN_H_
