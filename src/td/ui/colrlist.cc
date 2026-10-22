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

/* $Header:   F:\projects\c&c\vcs\code\colrlist.cpv   1.9   16 Oct 1995 16:50:02
 * JOE_BOSTIC  $ */
/***********************************************************************************************
 ***             C O N F I D E N T I A L  ---  W E S T W O O D   S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : LIST.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 01/15/95 *
 *                                                                                             *
 *                  Last Update : April 19, 1995 [BRR] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: * ColorListClass::Add_Item -- Adds an item to the list *
 *   ColorListClass::ColorListClass -- Class constructor *
 *   ColorListClass::DrawItem -- Draws one text line *
 *   ColorListClass::RemoveItem -- Removes an item from the list *
 *   ColorListClass::Set_Selected_Style -- tells how to draw selected item *
 *   ColorListClass::~ColorListClass -- Class destructor *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

/***************************************************************************
 * ColorListClass::ColorListClass -- class constructor                     *
 *                                                                         *
 * INPUT:                                                                  *
 *      id               button ID                                         *
 *      region         the list's region, in pixels                        *
 *      list            ptr to array of char strings to list               *
 *    flags          flags for mouse, style of listbox                     *
 *      up,down         pointers to shapes for up/down buttons             *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:          01/05/1995 MML : Created.                             *
 *=========================================================================*/
#include "td/ui/colrlist.h"

#include <cstddef>
#include <optional>
#include <span>

#include "base/array.h"
#include "base/rect.h"
#include "engine/gfx/palette_index.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"
#include "td/core/defines.h"
#include "td/data/text.h"
#include "td/startup/conquer.h"
#include "td/ui/dialog.h"

namespace td {

ColorListClass::ColorListClass(const game::WidgetSkin& skin, int id,
                               const base::Rect& region, FontType font,
                               TextPrintType flags,
                               std::span<const std::byte> up,
                               std::span<const std::byte> down)
    : game::ListBox(skin, id, region, font, flags, up, down) {}

/***************************************************************************
 * ColorListClass::~ColorListClass -- Class destructor                     *
 *                                                                         *
 * INPUT:                                                                  *
 *      none.                                                              *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
ColorListClass::~ColorListClass() { Colors.clear(); }

/***************************************************************************
 * ColorListClass::Add_Item -- Adds an item to the list                    *
 *                                                                         *
 * INPUT:                                                                  *
 *      text      text to add to list                                      *
 *      color      color for item                                          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      position of item in the list                                       *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
int ColorListClass::Add_Item(const char* text,
                             const engine::gfx::PaletteIndex color) {
  // ListBox adds nothing for a null text; keep Colors parallel to it.
  if (text == nullptr) {
    return Count() - 1;
  }
  Colors.push_back(color);
  return game::ListBox::AddItem(text);
}

/***************************************************************************
 * ColorListClass::Add_Item -- Adds an item to the list                    *
 *                                                                         *
 * INPUT:                                                                  *
 *      text      text to add to list                                      *
 *      color      color for item                                          *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      position of item in the list                                       *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
int ColorListClass::Add_Item(int text, const engine::gfx::PaletteIndex color) {
  // Not ListBox::AddItem(int): that would call back into the virtual
  // AddItem(const char*) and add a second color.
  return Add_Item(text == TXT_NONE ? nullptr : Text_String(text), color);
}

/***************************************************************************
 * ColorListClass::RemoveItem -- Removes an item from the list            *
 *                                                                         *
 * INPUT:                                                                  *
 *      text      ptr to item to remove                                    *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
void ColorListClass::RemoveItem(int index) {
  if (index >= 0 && index < Count()) {
    Colors.erase(Colors.begin() + index);
    game::ListBox::RemoveItem(index);
  }
}

/***************************************************************************
 * ColorListClass::Set_Selected_Style -- tells how to draw selected item   *
 *                                                                         *
 * INPUT:                                                                  *
 *      style      style to draw                                           *
 *      color      color to draw the special style in; -1 = use item's color*
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
void ColorListClass::Set_Selected_Style(
    SelectStyleType style,
    const std::optional<engine::gfx::PaletteIndex> color) {
  Style = style;
  SelectColor = color;
}

/***************************************************************************
 * ColorListClass::DrawItem -- Draws one text line                       *
 *                                                                         *
 * INPUT:                                                                  *
 *      index         index into List of item to draw                      *
 *      x,y         x,y coords to draw at                                  *
 *      width         maximum width allowed for text                       *
 *      selected      true = this item is selected                         *
 *                                                                         *
 * OUTPUT:                                                                 *
 *      none.                                                              *
 *                                                                         *
 * WARNINGS:                                                               *
 *      none.                                                              *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
void ColorListClass::DrawItem(PixelView& view, int index, int x, int y,
                              int width, bool selected) {
  const TextPrinter item(view,
                         {base::At(Colors, index), game::kTransparentBlack,
                          font().As<FontType>(), print_flags()});
  /*
  ** Draw a non-selected item in its color
  */
  if (!selected) {
    item.PrintClipped(Item(index), {x, y}, width, tabs());
    return;
  }

  /*
  ** For selected items, choose the right color & style:
  */
  const engine::gfx::PaletteIndex color =
      SelectColor.value_or(base::At(Colors, index));

  const TextPrinter highlighted(view, {color, game::kTransparentBlack,
                                       font().As<FontType>(), print_flags()});

  switch (Style) {
    /*
    **	NONE: Just print the string in its native color
    */
    case SELECT_NONE:
      item.PrintClipped(Item(index), {x, y}, width, tabs());
      break;

    /*
    **	HIGHLIGHT: Draw the string in the highlight color (SelectColor must
    **	be set)
    */
    case SELECT_HIGHLIGHT:
      if (font() == FontType::k6PointGradient) {
        highlighted.With(TPF_BRIGHT_COLOR)
            .PrintClipped(Item(index), {x, y}, width, tabs());
      } else {
        highlighted.PrintClipped(Item(index), {x, y}, width, tabs());
      }
      break;

    /*
    **	BOX: Draw a box around the item in the current select color
    */
    case SELECT_BOX:
      view.DrawRect(base::Rect{x, y, width - 1, line_height() - 1}, color);
      item.PrintClipped(Item(index), {x, y}, width, tabs());
      break;

    /*
    **	BAR: draw a color bar under the text
    */
    case SELECT_BAR:
      if (font() == FontType::k6PointGradient) {
        view.FillRect(base::Rect{x, y, width, line_height()},
                      SelectColor.value_or(engine::gfx::PaletteIndex{255}));
        item.With(TPF_BRIGHT_COLOR)
            .PrintClipped(Item(index), {x, y}, width, tabs());
      } else {
        view.FillRect(base::Rect{x, y, width - 1, line_height() - 1},
                      SelectColor.value_or(engine::gfx::PaletteIndex{255}));
        item.PrintClipped(Item(index), {x, y}, width, tabs());
      }
      break;

    /*
    **	INVERT: Draw text as the background color on foreground color
    */
    case SELECT_INVERT:
      if (font() == FontType::k6PointGradient) {
        view.FillRect(base::Rect{x, y, width, line_height()},
                      base::At(Colors, index));
        // Black text on the transparent color; the names only look swapped.
        TextPrinter(view, {game::kBlack, game::kTransparentBlack,
                           font().As<FontType>(), print_flags()})
            .PrintClipped(Item(index), {x, y}, width, tabs());
      } else {
        view.FillRect(base::Rect{x, y, width - 1, line_height() - 1},
                      base::At(Colors, index));
        TextPrinter(view, {game::kLightGrey, game::kTransparentBlack,
                           font().As<FontType>(), print_flags()})
            .PrintClipped(Item(index), {x, y}, width, tabs());
      }
      break;
    default:
      break;
  }
}

}  // namespace td
