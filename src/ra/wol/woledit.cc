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

/***************************************************************************
 * WOLEditClass -- Derived from EditField, includes changes I wanted for
 *                 wolapi integration stuff.
 *					Note: An editbox of this class cannot be
 *made read-only. See comment below. HISTORY:    07/17/1998 ajw : Created.
 *=========================================================================*/

#include "ra/wol/woledit.h"

#include "base/flags.h"
#include "base/point.h"
#include "engine/gfx/font.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/control.h"
#include "game/ui/font_id.h"
#include "game/ui/gadget.h"
#include "game/ui/input.h"
#include "game/ui/standard_colors.h"
#include "game/ui/text_color.h"
#include "ra/core/defines.h"
#include "ra/startup/game_state.h"
#include "ra/ui/dialog.h"

namespace ra {

using enum engine::window::KeyNumber;

//***********************************************************************************************
void WOLEditClass::DrawText(PixelView& view, const char* text) {
  //	Only difference between this and EditField: cursor shows up when
  //	string is at MaxLength.

  const TextPrintType flags =
      HasFocus() ? TPF_BRIGHT_COLOR : static_cast<TextPrintType>(0);

  const TextPrinter printer(view,
                            {&game::SchemeOf(color()), game::kTransparentBlack,
                             font().As<FontType>(), print_flags() | flags});
  printer.PrintClipped(text, {x() + 1, y() + 1}, width() - 2);

  const FontStyle style =
      TextFontStyle(font().As<FontType>(), print_flags() | flags);
  const int text_width = StringPixelWidth(style, text);
  if (HasFocus() &&  //	strlen(text) < MaxLength &&
      text_width + StringPixelWidth(style, "_") < width() - 2) {
    printer.PrintClipped("_", {x() + 1 + text_width, y() + 1}, -1);
  }
}

//***********************************************************************************************
//	Override of EditField::Action, because the base class does not behave
// correctly in certain circumstances. 	(Escape key is being processed as enter
// key.) 	Again, I'm not about to change the base class directly, as I'm
// trying to have as minimal an affect as possible on 	the current game code.
// -ajw
bool WOLEditClass::Action(InputFlags flags, engine::window::KeyNumber& key,
                          base::Point event_position) {
  //	(Mostly duplicated from base class ::Action)
  /*	For some painful reason, IsReadOnly is private in the base class, so I
     can't do the following. For this reason, don't make a WOLEditClass edit box
     read-only.

          //
          // If this is a read-only edit box, it's a display-only device
          //
          if (IsReadOnly) {
                  return(false);
          }
  */

  // debugprint( "WOLEditClass::Action this=%i, flags=0x%x, key=0x%x\n", this,
  // flags, key );
  //
  //	If the left mouse button is pressed over this gadget, then set the focus
  // to 	this gadget. The event flag is cleared so that no button ID
  // number is returned.
  //
  if (base::Any(flags & InputFlags::kLeftPress)) {
    flags &= ~InputFlags::kLeftPress;
    SetFocus();
    FlagToRedraw();  // force to draw cursor
  }

  //
  //	Handle keyboard events here. Normally, the key is added to the string,
  // but if the 	RETURN key is pressed, then the button ID number is
  // returned from the Input() 	function.
  //
  if (base::Any(flags & InputFlags::kKeyboard) && HasFocus()) {
    //
    //	Process the keyboard character. If indicated, consume this keyboard
    // event 	so that the edit gadget ID number is not returned.
    //
    if (key == KN_ESC) {
      ClearFocus();
      flags = InputFlags::kNone;

    } else {
      const auto ascii = game::TheKeyboard().TypedCharacter(key);

      //
      // Filter out all special keys except return and backspace
      //
      if (ascii >= ' ' || key == KN_RETURN || key == KN_BACKSPACE) {
        if (((!base::Any(flags & InputFlags::kLeftRelease)) &&
             (!base::Any(flags & InputFlags::kRightRelease))) &&
            TypeCharacter(ascii)) {
          flags &= ~InputFlags::kKeyboard;
          key = KN_NONE;
        }

      } else {
        if (key == KN_TAB) {
          TheGameState().tab_key_pressed() = true;
        }
        flags &= ~InputFlags::kKeyboard;
        key = KN_NONE;
      }
    }

  } else {
    //	ajw added
    //		if( key == ( KN_ESC | kKeyReleaseBit ) && ( key & kKeyAltBit )
    //)
    //		{
    // ClearFocus();
    flags = InputFlags::kNone;
    key = KN_NONE;
    //		}
  }

  // This reimplements EditField::Action with WOL-specific key handling rather
  // than extending it, and finishes the same way EditField does.
  // NOLINTNEXTLINE(bugprone-parent-virtual-call)
  return game::Control::Action(flags, key, event_position);
}

}  // namespace ra
