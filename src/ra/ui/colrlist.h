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

/* $Header: /CounterStrike/COLRLIST.H 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : COLRLIST.H *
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

#ifndef CNC_RED_ALERT_RA_UI_COLRLIST_H_
#define CNC_RED_ALERT_RA_UI_COLRLIST_H_

#include <cstddef>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "game/ui/list_box.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

/***************************************************************************
** This class adds the ability for every list item to have a different color.
*/
class ColorListClass : public game::ListBox {
 public:
  /*********************************************************************
  ** These enums are the ways a selected item can be drawn
  */
  // lint -esym(578,SELECT_NONE)
  enum class SelectStyleType {
    SELECT_NORMAL,     // selected items aren't drawn differently
    SELECT_HIGHLIGHT,  // item is highlighted
    SELECT_BOX,        // draw a box around the item
    SELECT_BAR,        // draw a bar behind the item
    SELECT_INVERT      // draw the string inverted
  };
  using enum SelectStyleType;

  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  ColorListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                 int id, const base::Rect& region, FontType font,
                 TextPrintType flags, std::span<const std::byte> up,
                 std::span<const std::byte> down);
  ~ColorListClass() override;
  ColorListClass(const ColorListClass&) = delete;
  ColorListClass& operator=(const ColorListClass&) = delete;
  ColorListClass(ColorListClass&&) = delete;
  ColorListClass& operator=(ColorListClass&&) = delete;

  int AddItem(const char* text) override { return Add_Item(text, nullptr); }
  int AddItem(int text) override { return Add_Item(text, nullptr); }
  virtual int Add_Item(const char* text, RemapControlType* color);
  virtual int Add_Item(int text, RemapControlType* color);
  void RemoveItem(const char* text) override {
    game::ListBox::RemoveItem(text);
  }
  void RemoveItem(int index) override;

  virtual void Set_Selected_Style(SelectStyleType style,
                                  RemapControlType* color = nullptr);

  /*
  **	This is the list of colors for each item.
  */
  std::vector<RemapControlType*> Colors;

 protected:
  void DrawItem(PixelView& view, int index, int x, int y, int width,
                bool selected) override;

  /*
  **	This tells how to draw the selected item.
  */
  SelectStyleType Style{SELECT_HIGHLIGHT};
  RemapControlType* SelectColor{nullptr};
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_COLRLIST_H_
