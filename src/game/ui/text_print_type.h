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

// File: The style flags of the text printers, the same in both games.

#ifndef CNC_RED_ALERT_GAME_UI_TEXT_PRINT_TYPE_H_
#define CNC_RED_ALERT_GAME_UI_TEXT_PRINT_TYPE_H_

#include "base/attributes.h"
#include "base/flags.h"

namespace game {

// The style flags of a TextPrinter: shadow, justification and colour.
// The font is a separate FontType.
enum class CNC_FLAG_ENUM TextPrintType {
  TPF_NONE = 0x0000,          // No style flags.
  TPF_NOSHADOW = 0x0010,      // Don't have any shadow.
  TPF_DROPSHADOW = 0x0020,    // Use a simple drop shadow.
  TPF_FULLSHADOW = 0x0040,    // Use a full outline shadow.
  TPF_LIGHTSHADOW = 0x0080,   // Use engraved drop 'shadow' color.
  TPF_CENTER = 0x0100,        // Center about the X axis.
  TPF_RIGHT = 0x0200,         // Right justify text.
  TPF_MEDIUM_COLOR = 0x1000,  // Use medium color for all text gradient
  TPF_BRIGHT_COLOR = 0x2000,  // Use bright color for all text gradient
  TPF_USE_GRAD_PAL = 0x4000   // Use a gradient palette based on fore color
};

}  // namespace game

template <>
inline constexpr bool base::kIsFlagEnum<game::TextPrintType> = true;

#endif  // CNC_RED_ALERT_GAME_UI_TEXT_PRINT_TYPE_H_
