/*
**	Command & Conquer Red Alert(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// File: TextColor, the colour of a widget's text in either game, and the
// colour scheme Red Alert's colours come from.

#ifndef CNC_RED_ALERT_GAME_UI_TEXT_COLOR_H_
#define CNC_RED_ALERT_GAME_UI_TEXT_COLOR_H_

#include <variant>

#include "absl/log/check.h"
#include "engine/gfx/palette_index.h"

namespace game {

// A complete color scheme: the player's remap table, the font remap table,
// and the colors for dialog boxes and buttons.
struct RemapControlType {
  engine::gfx::PaletteIndex BrightColor;  // Highlight (bright) color index.
  engine::gfx::PaletteIndex Color;        // Normal color index.
  unsigned char RemapTable[256]{};        // Actual remap table.
  unsigned char FontRemap[16]{};          // Remap table for gradient font.
  engine::gfx::PaletteIndex
      Shadow;  // Color of shadowed edge of a raised button.
  engine::gfx::PaletteIndex Background;  // Background fill color for buttons.
  engine::gfx::PaletteIndex
      Corners;  // Transition color between shadow and highlight.
  engine::gfx::PaletteIndex Highlight;  // Bright edge of raised button.
  engine::gfx::PaletteIndex Box;        // Color for dialog box border.
  engine::gfx::PaletteIndex Bright;     // Color used for highlighted text.
  engine::gfx::PaletteIndex
      Underline;                  // Color for underlining dialog box titles.
  engine::gfx::PaletteIndex Bar;  // Selected entry list box background color.
};

// A text colour either game's widgets can hold: Red Alert colours text with a
// colour scheme, Tiberian Dawn with a palette index. A scheme is not owned;
// it must outlive the colour.
using TextColor =
    std::variant<engine::gfx::PaletteIndex, const RemapControlType*>;

// Returns the colour scheme in `color`. CHECK-fails if it holds a palette
// index, or a null scheme.
inline const RemapControlType& SchemeOf(const TextColor& color) {
  const auto* scheme = std::get_if<const RemapControlType*>(&color);
  CHECK(scheme != nullptr && *scheme != nullptr);
  return **scheme;
}

// Returns the palette index in `color`. CHECK-fails if it holds a scheme.
inline engine::gfx::PaletteIndex PaletteIndexOf(const TextColor& color) {
  const auto* index = std::get_if<engine::gfx::PaletteIndex>(&color);
  CHECK(index != nullptr);
  return *index;
}

}  // namespace game

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_COLOR_H_
