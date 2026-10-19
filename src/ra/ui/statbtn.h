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

/* $Header: /CounterStrike/STATBTN.H 1     3/03/97 10:25a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : STATBTN.H *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 01/15/95 *
 *                                                                                             *
 *                  Last Update : January 15, 1995 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#ifndef CNC_RED_ALERT_RA_UI_STATBTN_H_
#define CNC_RED_ALERT_RA_UI_STATBTN_H_

#include <cstdint>
#include <string>
#include <vector>

#include "base/point.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/gadget.h"
#include "ra/core/defines.h"

namespace ra {

class StaticButtonClass final : public game::Gadget {
 public:
  StaticButtonClass();
  // A button with its top left corner at `position`, `w` by `h` pixels; -1 for
  // either fits it to the text.
  StaticButtonClass(int id, const char* text, FontType font,
                    TextPrintType style, base::Point position, int w = -1,
                    int h = -1);
  void Set_Text(const char* text);

 protected:
  void Draw(PixelView& view) override;
  void Draw_Background(PixelView& view);
  void Draw_Text(PixelView& view, const char* text);

  /*
  **	If a background is to be preserved for this button, then this will point
  *to *	a buffer that holds a pristine background image.
  */
  std::vector<uint8_t> Background;

  // The button's own copy of its text; empty for no text.
  std::string String;

  /*
  **	This is the print flags to use when rendering this button's text.
  */
  FontType TextFont = FontType::k8Point;
  TextPrintType PrintFlags;
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_STATBTN_H_
