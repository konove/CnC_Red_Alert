// File: WidgetSkin, what a game supplies to draw the game::*<Skin> widgets.

#ifndef CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_
#define CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_

#include <concepts>
#include <cstddef>
#include <span>

#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"

namespace game {

// A game's look, as static functions, types and constants the widget
// templates use (ra::UiSkin, td::UiSkin). The widgets keep the logic both
// games share; the skin draws each part the way its game always has.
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
concept WidgetSkin =
    requires(PixelView& view, std::span<const std::byte> shapes, int n) {
      { Skin::Draw_Shape(view, shapes, n, n, n) } -> std::same_as<void>;
    };

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_WIDGET_SKIN_H_
