// File: WidgetSkin, the interface through which a game draws the shared
// widgets, and StaticWidgetSkin, the concept the widget templates still take
// until each moves onto the interface.

#ifndef CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_
#define CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_

#include <concepts>
#include <cstddef>
#include <span>
#include <string_view>

#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/font.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/font_id.h"
#include "game/ui/text_color.h"
#include "game/ui/text_print_type.h"

namespace game {

// The numbers in which the games' widgets behave differently.
struct WidgetMetrics {
  int gauge_thumb_pixels;  // A press this near the thumb grabs it.
  int edit_height_pad;     // Edit field height above the font's.
  bool list_out_of_range_selects_first;  // Else the selection stays.
};

// A game's look: everything the shared widgets leave to the game, from the
// text a string id names to how a button's box is drawn. The widgets keep the
// logic both games share and call a skin for each part they draw, so each
// game's widgets look the way they always have.
//
// Each game implements it once (ra::UiSkin, td::UiSkin) as a stateless object,
// kUiSkin, that every widget it builds holds a reference to; tests use
// FakeWidgetSkin. kUiSkin is constant-initialized: the sidebar's static
// buttons are built before main() and take it in their constructors. So the
// constructor is constexpr and the destructor trivial; nothing deletes a skin
// through this interface, so the destructor is protected and not virtual.
//
// Example:
//   inline constexpr UiSkin kUiSkin{};
//   const int width = kUiSkin.TextWidth(FontType::k6Point, TPF_NONE, "OK");
//
// Every function is pure and the destructor must stay trivial, so nothing
// out of line gives the vtable a home: each translation unit that needs it
// emits its own copy (-Wweak-vtables), which costs only link time.
#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wweak-vtables"
#endif
class WidgetSkin {
 public:
  static constexpr int kTextNone = 0;  // Both games' TXT_NONE.

  WidgetSkin(const WidgetSkin&) = delete;
  WidgetSkin& operator=(const WidgetSkin&) = delete;
  WidgetSkin(WidgetSkin&&) = delete;
  WidgetSkin& operator=(WidgetSkin&&) = delete;

  // The game's widget metrics.
  [[nodiscard]] virtual WidgetMetrics Metrics() const = 0;

  // Draws frame `frame` of `shapes` at (x, y) in the main window.
  virtual void DrawShape(PixelView& view, std::span<const std::byte> shapes,
                         int frame, int x, int y) const = 0;

  // Looks up text number `id`. Returns nullptr if there is none. The games'
  // text comes from their string tables and lives as long as the program; a
  // caller that keeps it past the skin's life should copy it.
  [[nodiscard]] virtual const char* TextString(int id) const = 0;

  // The width of `text` and the line height in `font` with `flags`.
  [[nodiscard]] virtual int TextWidth(FontId font, TextPrintType flags,
                                      std::string_view text) const = 0;
  [[nodiscard]] virtual int TextHeight(FontId font,
                                       TextPrintType flags) const = 0;

  // The font style `font` and `flags` select.
  [[nodiscard]] virtual FontStyle FontStyleFor(FontId font,
                                               TextPrintType flags) const = 0;

  // Draws a text button's box, and its caption centered at `at`, in its
  // state.
  virtual void DrawButtonBox(PixelView& view, const base::Rect& box,
                             FontId font, TextPrintType flags, bool disabled,
                             bool pressed) const = 0;
  virtual void PrintButtonText(PixelView& view, std::string_view text,
                               base::Point at, FontId font, TextPrintType flags,
                               bool disabled, bool pressed, bool on) const = 0;

  // `amount` scaled by numerator/denominator in the game's gauge fixed-point
  // arithmetic.
  [[nodiscard]] virtual int Scale(int amount, int numerator,
                                  int denominator) const = 0;

  // Draws a gauge's body (sunken) or thumb (raised).
  virtual void DrawGaugeBox(PixelView& view, const base::Rect& box,
                            bool raised) const = 0;

  // The colour a gauge fills up to its value with.
  [[nodiscard]] virtual engine::gfx::PaletteIndex GaugeFillColor() const = 0;

  // The flags and colour an edit field draws its text with.
  [[nodiscard]] virtual TextPrintType EditFlags(TextPrintType flags) const = 0;
  [[nodiscard]] virtual TextColor EditDefaultColor() const = 0;

  // Draws an edit field's box, and its text at `at` with the cursor after it
  // while it has the focus and room for another character.
  virtual void DrawEditBox(PixelView& view, const base::Rect& box) const = 0;
  virtual void DrawEditText(PixelView& view, std::string_view text,
                            base::Point at, int width, TextColor color,
                            FontId font, TextPrintType flags, bool focused,
                            int max_length) const = 0;

  // Draws a list box's frame, and one of its lines, highlighted when
  // `selected`.
  virtual void DrawListBox(PixelView& view, const base::Rect& box) const = 0;
  virtual void DrawListEntry(PixelView& view, std::string_view text,
                             const base::Rect& line, FontId font,
                             TextPrintType flags, bool selected,
                             std::span<const int> tabs) const = 0;

  // Prints a text label, unclipped or clipped to `width` pixels.
  virtual void PrintLabel(PixelView& view, std::string_view text,
                          base::Point at, TextColor color, FontId font,
                          TextPrintType flags) const = 0;
  virtual void PrintClipped(PixelView& view, std::string_view text,
                            base::Point at, TextColor color, FontId font,
                            TextPrintType flags, int width) const = 0;

  // Draws a check box's frame and fill, ticked when `on`.
  virtual void DrawCheckBox(PixelView& view, const base::Rect& box,
                            bool on) const = 0;

 protected:
  constexpr WidgetSkin() = default;
  ~WidgetSkin() = default;
};
#ifdef __clang__
#pragma clang diagnostic pop
#endif

// Transitional: the widgets not yet moved onto WidgetSkin are templates over
// a skin of static functions, types and constants (ra::UiSkin, td::UiSkin,
// the tests' skins). It goes once the last widget has moved.
//
// A game's look, as static functions, types and constants the widget
// templates use. The widgets keep the logic both games share; the skin draws
// each part the way its game always has.
//
// The concept checks only Draw_Shape(), what the first shared widget needed;
// the widgets shared since use much more (the fonts, the text, the gauge and
// list drawing), and a skin missing any of it fails where the widget uses it.
//
// The widget templates keep their virtual members although the
// portability-template-virtual-member-function check reports them wherever a
// translation unit names a specialization without emitting its vtable. The
// hazard it guards against, an override that does not compile for some skin
// and fails only in the unit that emits the vtable, cannot occur: the only
// skins are the two games', and each supplies everything every override uses.
template <class Skin>
concept StaticWidgetSkin =
    requires(PixelView& view, std::span<const std::byte> shapes, int n) {
      { Skin::Draw_Shape(view, shapes, n, n, n) } -> std::same_as<void>;
    };

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_
