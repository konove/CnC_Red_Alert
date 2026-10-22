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

/* $Header: /CounterStrike/COLRLIST.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : COLRLIST.CPP *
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

#include "ra/ui/colrlist.h"

#include <cstddef>
#include <span>

#include "base/array.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/list_box.h"
#include "game/ui/standard_colors.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"
#include "ra/data/text.h"
#include "ra/data/text_ids.h"
#include "ra/ui/dialog.h"

namespace ra {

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
ColorListClass::~ColorListClass() {
  Colors.clear();
  SelectColor = nullptr;
}

/***************************************************************************
 * ColorListClass::Add_Item -- Adds an item to the list                    *
 *                                                                         *
 * INPUT:                                                                  *
 *		text		text to add to list * color		color
 *for item                                          		*
 *                                                                         *
 * OUTPUT:                                                                 *
 *		position of item in the list *
 *                                                                         *
 * WARNINGS:                                                               *
 *		none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
int ColorListClass::Add_Item(const char* text, RemapControlType* color) {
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
 *		text		text to add to list * color		color
 *for item                                          		*
 *                                                                         *
 * OUTPUT:                                                                 *
 *		position of item in the list *
 *                                                                         *
 * WARNINGS:                                                               *
 *		none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
int ColorListClass::Add_Item(int text, RemapControlType* color) {
  // Not ListBox::AddItem(int): that would call back into the virtual
  // AddItem(const char*) and add a second color.
  return Add_Item(text == TXT_NONE ? nullptr : TextString(text), color);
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
 *		style		style to draw * color		color to draw
 *the special style in; -1 = use item's color	*
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *		none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
void ColorListClass::Set_Selected_Style(SelectStyleType style,
                                        RemapControlType* color) {
  Style = style;
  SelectColor = color;
}

/***************************************************************************
 * ColorListClass::DrawItem -- Draws one text line                       *
 *                                                                         *
 * INPUT:                                                                  *
 *		index			index into List of item to draw
 ** x,y			x,y coords to draw at * width			maximum
 *width allowed for text                       		* selected
 *true = this item is selected                         		*
 *                                                                         *
 * OUTPUT:                                                                 *
 *		none. *
 *                                                                         *
 * WARNINGS:                                                               *
 *		none. *
 *                                                                         *
 * HISTORY:                                                                *
 *   04/19/1995 BRR : Created.                                             *
 *=========================================================================*/
void ColorListClass::DrawItem(PixelView& view, int index, int x, int y,
                              int width, bool selected) {
  RemapControlType* color = nullptr;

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
  if (SelectColor == nullptr) {
    color = base::At(Colors, index);
  } else {
    color = SelectColor;
  }

  switch (Style) {
    /*
    **	NONE: Just print the string in its native color
    */
    case SELECT_NORMAL:
      item.PrintClipped(Item(index), {x, y}, width, tabs());
      break;

    /*
    **	HIGHLIGHT: Draw the string in the highlight color (SelectColor must
    **	be set)
    */
    case SELECT_HIGHLIGHT:
      if (font() == FontType::k6PointGradient) {
        TextPrinter(view,
                    {color, game::kTransparentBlack, font().As<FontType>(),
                     print_flags() | TPF_BRIGHT_COLOR})
            .PrintClipped(Item(index), {x, y}, width, tabs());
      } else {
        TextPrinter(view, {color, game::kTransparentBlack,
                           font().As<FontType>(), print_flags()})
            .PrintClipped(Item(index), {x, y}, width, tabs());
      }
      break;

    /*
    **	BOX: Draw a box around the item in the current select color
    */
    case SELECT_BOX:
      view.DrawRect(base::Rect{x, y, width - 1, line_height() - 1},
                    color->Color);
      item.PrintClipped(Item(index), {x, y}, width, tabs());
      break;

    /*
    **	BAR: draw a color bar under the text
    */
    case SELECT_BAR:
      if (font() == FontType::k6PointGradient) {
        view.FillRect(base::Rect{x, y, width, line_height()}, color->Color);
        item.With(TPF_BRIGHT_COLOR)
            .PrintClipped(Item(index), {x, y}, width, tabs());
      } else {
        view.FillRect(base::Rect{x, y, width - 1, line_height() - 1},
                      color->Color);
        item.PrintClipped(Item(index), {x, y}, width, tabs());
      }
      break;

    /*
    **	INVERT: Draw text as the background color on foreground color
    */
    case SELECT_INVERT:
      view.FillRect(base::Rect{x, y, width, line_height()},
                    base::At(Colors, index)->Color);
      break;
    default:
      break;
  }
}

}  // namespace ra
