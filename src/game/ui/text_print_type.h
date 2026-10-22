#ifndef CNC_RED_ALERT_GAME_UI_TEXT_PRINT_TYPE_H_
#define CNC_RED_ALERT_GAME_UI_TEXT_PRINT_TYPE_H_

// File: The style flags of the text printers, the same in both games.

#include "base/attributes.h"
#include "base/flags.h"

namespace game {

// The style flags of a TextPrinter: shadow, justification and colour.
// The font is a separate FontType.
enum class CNC_FLAG_ENUM TextPrintType {
  TPF_NONE = 0x0000,          // No style flags.
  TPF_NOSHADOW = 0x0010,      // Don't have any shadow.
  TPF_DROPSHADOW = 0x0020,    //	Use a simple drop shadow.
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
