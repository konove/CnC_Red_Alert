/*
**	Command & Conquer(tm)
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

/* $Header:   F:\projects\c&c\vcs\code\cheklist.cpv   2.18   16 Oct 1995
 * 16:48:36   JOE_BOSTIC  $ */
/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : CHEKLIST.CPP                             *
 *                                                                         *
 *                   Programmer : Bill Randolph                            *
 *                                                                         *
 *                   Start Date : February 16, 1995                        *
 *                                                                         *
 *                  Last Update : February 16, 1995   [BR]                 *
 *                                                                         *
 *-------------------------------------------------------------------------*
 * Functions:                                                              *
 *   CheckListClass::Action -- action function for this class              *
 *   CheckListClass::CheckListClass -- constructor                         *
 *   CheckListClass::Check_Item -- [un]checks an items                     *
 *   CheckListClass::~CheckListClass -- destructor                         *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

/***************************************************************************
 * CheckListClass::CheckListClass -- constructor                           *
 *                                                                         *
 * INPUT:                                                                  *
 *      id         control ID for this list box                            *
 *      x         x-coord                                                  *
 *      y         y-coord                                                  *
 *      w         width                                                    *
 *      h         height                                                   *
 *      flags      mouse event flags                                       *
 *      up         ptr to Up-arrow shape                                   *
 *      down      ptr to Down-arrow shape                                  *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/16/1995 BR : Created.                                              *
 *=========================================================================*/
#include "td/ui/cheklist.h"

#include <cstddef>
#include <span>

#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/window/keyboard.h"
#include "game/ui/list_box.h"
#include "game/ui/widget_skin.h"
#include "td/core/defines.h"

namespace td {

CheckListClass::CheckListClass(const game::WidgetSkin& skin, int id,
                               const base::Rect& region, FontType font,
                               TextPrintType flags,
                               std::span<const std::byte> up,
                               std::span<const std::byte> down)
    : game::ListBox(skin, id, region, font, flags, up, down) {}

/***************************************************************************
 * CheckListClass::Check_Item -- [un]checks an items                       *
 *                                                                         *
 * INPUT:                                                                  *
 *      index         index of item to check or uncheck                    *
 *      checked      0 = uncheck, non-zero = check                         *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/16/1995 BR : Created.                                              *
 *=========================================================================*/
void CheckListClass::Check_Item(int index, int checked) {
  // The glyph lives in the item's first character, which the list now owns.
  if (index >= 0 && index < Count() &&
      !items().at(base::ToSize(index)).empty()) {
    mutable_items().at(base::ToSize(index)).at(0) =
        checked ? kCheckChar : kUncheckChar;
    FlagToRedraw();
  }
}

/***************************************************************************
 * CheckListClass::Is_Checked -- returns checked state of an item          *
 *                                                                         *
 * INPUT:                                                                  *
 *      index         index of item to query                               *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      0 = item is unchecked, 1 = item is checked                         *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/16/1995 BR : Created.                                              *
 *=========================================================================*/
bool CheckListClass::Is_Checked(int index) const {
  return index >= 0 && index < Count() &&
         !items().at(base::ToSize(index)).empty() &&
         items().at(base::ToSize(index)).at(0) == kCheckChar;
}

/***************************************************************************
 * CheckListClass::Action -- action function for this class                *
 *                                                                         *
 * INPUT:                                                                  *
 *      flags      the reason we're being called                           *
 *      key      the KN_number that was pressed                            *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      true = event was processed, false = event not processed            *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   02/16/1995 BR : Created.                                              *
 *=========================================================================*/
bool CheckListClass::Action(InputFlags flags, engine::window::KeyNumber& key,
                            base::Point event_position) {
  /*
  ** If this is a read-only list, it's a display-only device
  */
  if (IsReadOnly) {
    return false;
  }

  /*
  **	Invoke parents Action first, so it can set the SelectedIndex if needed.
  */
  const bool rc = game::ListBox::Action(flags, key, event_position);

  /*
  **	Now, if this event was a left-press, toggle the checked state of the
  **	current item.
  */
  if (base::Any(flags & InputFlags::kLeftPress)) {
    if (Is_Checked(selected_index())) {
      Check_Item(selected_index(), 0);
    } else {
      Check_Item(selected_index(), 1);
    }
  }

  return rc;
}

}  // namespace td
