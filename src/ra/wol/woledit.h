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

#ifndef CNC_RED_ALERT_RA_WOL_WOLEDIT_H_
#define CNC_RED_ALERT_RA_WOL_WOLEDIT_H_

/***************************************************************************
 * WOLEditClass -- Derived from EditField, includes changes I wanted for
 *                 wolapi integration stuff.
 *
 * HISTORY:    07/17/1998 ajw : Created.
 *=========================================================================*/

#include <span>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "game/ui/edit_field.h"
#include "game/ui/text_print_type.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

// Set by WOLEditClass::Action when Tab is pressed, and cleared by whoever
// reads it. The login dialog uses it to move focus between its two edit boxes,
// which EditField has no way to express on its own.

class WOLEditClass : public game::EditField {
 public:
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  WOLEditClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
               int id, std::span<char> text, int max_len, FontType font,
               TextPrintType flags, const base::Rect& region, EditStyle style)
      : game::EditField(skin, id, text, max_len, font, flags,
                        base::Point{region.x(), region.y()}, region.width(),
                        region.height(), style) {}

 protected:
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;  //	Override of base
  void DrawFieldText(PixelView& view,
                     const char* text) override;  //	Override of base
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_WOL_WOLEDIT_H_
