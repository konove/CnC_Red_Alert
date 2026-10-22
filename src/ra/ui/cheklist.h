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

/* $Header: /CounterStrike/CHEKLIST.H 1     3/03/97 10:24a Joe_bostic $ */
/***************************************************************************
 **   C O N F I D E N T I A L --- W E S T W O O D    S T U D I O S        **
 ***************************************************************************
 *                                                                         *
 *                 Project Name : Command & Conquer                        *
 *                                                                         *
 *                    File Name : CHEKLIST.H                               *
 *                                                                         *
 *                   Programmer : Bill Randolph                            *
 *                                                                         *
 *                   Start Date : February 16, 1995                        *
 *                                                                         *
 *                  Last Update : February 16, 1995   [BR]                 *
 *                                                                         *
 *-------------------------------------------------------------------------*
 *	This class behaves just like the standard list box, except that if the
 ** first character of a list entry is a space, clicking on it toggles the
 ** space with a check-mark ('\3').  This makes each entry in the list box
 ** "toggle-able".
 **
 *-------------------------------------------------------------------------*
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - */

#ifndef CNC_RED_ALERT_RA_UI_CHEKLIST_H_
#define CNC_RED_ALERT_RA_UI_CHEKLIST_H_

#include <cstddef>
#include <span>
#include <vector>

#include "absl/base/attributes.h"
#include "base/point.h"
#include "base/rect.h"
#include "engine/gfx/pixel_buffer.h"
#include "engine/window/keyboard.h"
#include "game/ui/list_box.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

// A list box whose items each carry a check mark the user can toggle by
// clicking. The checked state lives next to the text, not in it: Item()
// returns the item's text alone, and DrawItem() prepends the glyph.
class CheckListClass : public game::ListBox {
 public:
  /*
  **	Constructor/Destructor
  */
  // The analysis cannot follow the skin through the base-class constructor.
  // NOLINTNEXTLINE(clang-diagnostic-lifetime-safety-lifetimebound-violation)
  CheckListClass(const game::WidgetSkin& skin ABSL_ATTRIBUTE_LIFETIME_BOUND,
                 int id, const base::Rect& region, FontType font,
                 TextPrintType flags, std::span<const std::byte> up,
                 std::span<const std::byte> down);
  ~CheckListClass() override = default;
  CheckListClass(const CheckListClass&) = delete;
  CheckListClass& operator=(const CheckListClass&) = delete;
  CheckListClass(CheckListClass&&) = delete;
  CheckListClass& operator=(CheckListClass&&) = delete;

  int AddItem(int text) override { return game::ListBox::AddItem(text); }
  // Adds an unchecked item.
  int AddItem(const char* text) override;
  void RemoveItem(const char* text) override {
    game::ListBox::RemoveItem(text);
  }
  void RemoveItem(int index) override;

  /*
  **	Checkmark utility functions
  */
  void Check_Item(int index, bool checked);  // sets checked state of item
  [[nodiscard]] bool Is_Checked(int index) const;  // gets checked state of item

  void Set_Read_Only(bool rdonly) { IsReadOnly = rdonly; }

  /*
  **	This defines the ASCII value of the checkmark character & non-checkmark
  **	character.
  */
  static constexpr int kCheckChar = '\3';
  static constexpr int kUncheckChar = ' ';

 protected:
  bool Action(InputFlags flags, engine::window::KeyNumber& key,
              base::Point event_position) override;
  void DrawItem(PixelView& view, int index, int x, int y, int width,
                bool selected) override;

 private:
  // Checked state of each item, parallel to List.
  std::vector<bool> Checked;
  bool IsReadOnly{false};
};

}  // namespace ra

#endif  // CNC_RED_ALERT_RA_UI_CHEKLIST_H_
