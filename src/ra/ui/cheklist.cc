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

/* $Header: /CounterStrike/CHEKLIST.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : CHEKLIST.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 07/05/96 *
 *                                                                                             *
 *                  Last Update : July 6, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * CheckListClass::Action -- action function for this class *
 *   CheckListClass::AddItem -- Adds specifies text to check list box. *
 *   CheckListClass::CheckListClass -- constructor * CheckListClass::Check_Item
 *-- [un]checks an items                                         *
 *   CheckListClass::DrawItem -- draws a list box entry *
 *   CheckListClass::Item -- Fetches a pointer to the text associated with
 *the index.      * CheckListClass::RemoveItem -- Remove the item that matches
 *the text pointer specified.   * CheckListClass::SelectItem -- Set the
 *selected index to match the text pointer spe* CheckListClass::~CheckListClass
 *-- Destructor for check list object.                      *
 *   CheckListClass::~CheckListClass -- destructor *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/ui/cheklist.h"

#include <cstddef>
#include <cstdio>
#include <span>
#include <vector>

#include "absl/strings/str_format.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"
#include "ra/ui/color_scheme.h"
#include "ra/ui/dialog.h"

namespace ra {

CheckListClass::CheckListClass(const game::WidgetSkin& skin, int id,
                               const base::Rect& region, FontType font,
                               TextPrintType flags,
                               std::span<const std::byte> up,
                               std::span<const std::byte> down)
    : game::ListBox(skin, id, region, font, flags, up, down) {}

int CheckListClass::AddItem(const char* text) {
  const int index = game::ListBox::AddItem(text);
  // ListBox adds nothing for a null text; size to what it actually holds.
  Checked.resize(items().size(), false);
  return index;
}

void CheckListClass::RemoveItem(int index) {
  if (index >= 0 && index < Count()) {
    Checked.erase(Checked.begin() + index);
    game::ListBox::RemoveItem(index);
  }
}

void CheckListClass::Check_Item(int index, bool checked) {
  if (index >= 0 && index < Count() &&
      Checked.at(base::ToSize(index)) != checked) {
    Checked.at(base::ToSize(index)) = checked;
    FlagToRedraw();
  }
}

bool CheckListClass::Is_Checked(int index) const {
  return index >= 0 && index < Count() && Checked.at(base::ToSize(index));
}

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
    Check_Item(selected_index(), !Is_Checked(selected_index()));
  }

  return rc;
}

void CheckListClass::DrawItem(PixelView& view, int index, int x, int y,
                              int width, bool selected) {
  if (index >= Count()) {
    return;
  }

  char buffer[100] = "";
  buffer[0] = static_cast<char>(Is_Checked(index) ? kCheckChar : kUncheckChar);
  buffer[1] = ' ';
  absl::SNPrintF(&buffer[2], sizeof(buffer) - 2, "%s", Item(index));

  TextPrintType flags = print_flags();
  RemapControlType* scheme = Get_Color_Scheme();

  if (selected) {
    flags = flags | TPF_BRIGHT_COLOR;
    view.FillRect(base::Rect{x, y, width, line_height()}, scheme->Shadow);
  } else {
    if (!base::Any(flags & TPF_USE_GRAD_PAL)) {
      flags = flags | TPF_MEDIUM_COLOR;
    }
  }

  TextPrinter(view,
              {scheme, game::kTransparentBlack, font().As<FontType>(), flags})
      .PrintClipped(buffer, {x, y}, width, tabs());
}

}  // namespace ra
