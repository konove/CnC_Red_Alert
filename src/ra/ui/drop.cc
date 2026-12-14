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

/* $Header: /CounterStrike/DROP.CPP 1     3/03/97 10:24a Joe_bostic $ */
/***********************************************************************************************
 ***              C O N F I D E N T I A L  ---  W E S T W O O D  S T U D I O S
 ****
 ***********************************************************************************************
 *                                                                                             *
 *                 Project Name : Command & Conquer *
 *                                                                                             *
 *                    File Name : DROP.CPP *
 *                                                                                             *
 *                   Programmer : Joe L. Bostic *
 *                                                                                             *
 *                   Start Date : 01/24/96 *
 *                                                                                             *
 *                  Last Update : January 24, 1996 [JLB] *
 *                                                                                             *
 *---------------------------------------------------------------------------------------------*
 * Functions: *
 * - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - - -
 *- - - - - - - */

#include "ra/ui/drop.h"

#include <cstddef>
#include <span>

#include "absl/strings/match.h"
#include "base/array.h"
#include "base/flags.h"
#include "base/numeric.h"
#include "base/point.h"
#include "base/rect.h"
#include "base/strings/safe_string.h"
#include "engine/window/keyboard.h"
#include "game/ui/edit_field.h"
#include "game/ui/gadget.h"
#include "game/ui/gadget_list.h"
#include "game/ui/widget_skin.h"
#include "ra/core/defines.h"

namespace ra {

DropListClass::DropListClass(const game::WidgetSkin& skin, const int id,
                             const std::span<char> text, const int max_len,
                             const FontType font, const TextPrintType flags,
                             const base::Point position, const int width,
                             const int list_height,
                             const std::span<const std::byte> up,
                             const std::span<const std::byte> down)
    : game::EditField(skin, id, text, max_len, font, flags, position, width),
      ListHeight(list_height),
      DropButton(skin, 0, down,
                 base::Point{position.x() + width, position.y()}),
      List(skin, 0,
           base::Rect{position.x(), position.y() + DropButton.height(),
                      width + DropButton.width(), list_height},
           font, flags, up, down) {
  List.SetPeer(*this);
  DropButton.SetPeer(*this);
}

int DropListClass::Add_Item(const char* text) {
  base::SafeCopy(buffer().first(base::ToSize(max_length())), text);
  FlagToRedraw();
  return List.AddItem(text);
}

const char* DropListClass::Current_Item() { return List.SelectedItem(); }

int DropListClass::Current_Index() { return List.selected_index(); }

void DropListClass::Set_Selected_Index(int index) {
  if (static_cast<unsigned>(index) < static_cast<unsigned>(List.Count())) {
    List.SelectItem(index);
    base::SafeCopy(buffer().first(base::ToSize(max_length())),
                   List.Item(Current_Index()));
  } else {
    base::At(buffer(), 0) = '\0';
  }
}

void DropListClass::ClearFocus() {
  // Only losing the focus closes the list: Enable() and Disable() clear the
  // focus of a list that may not have it.
  if (HasFocus()) {
    Collapse();
  }
  game::EditField::ClearFocus();
}

void DropListClass::OnPeerAction(InputFlags flags,
                                 engine::window::KeyNumber& key,
                                 const game::Gadget& sender) {
  if ((&sender == &DropButton) && base::Any(flags & InputFlags::kLeftRelease)) {
    if (IsDropped) {
      Collapse();
      key = engine::window::ButtonKey(id());
    } else {
      Expand();
    }
  }

  if (&sender == &List) {
    base::SafeCopy(buffer().first(base::ToSize(max_length())),
                   List.SelectedItem());
    FlagToRedraw();
    key = engine::window::ButtonKey(id());
  }
}

void DropListClass::Expand() {
  // In no gadget list there is nowhere to put the list, and OnAdded() would
  // not add a dropped one later.
  if (IsDropped || list() == nullptr) {
    return;
  }
  List.set_region(base::Rect{x(), y() + 18, width(), ListHeight});
  // Second in the list: ahead of what it covers, whatever was added first
  // aside.
  list()->AddAfter(List, *list()->gadgets().front());
  List.FlagToRedraw();
  IsDropped = true;
}

void DropListClass::OnAdded(game::GadgetList& list) {
  list.AddAfter(DropButton, *this);
}

void DropListClass::OnRemoved(game::GadgetList& list) {
  Collapse();
  list.Remove(DropButton);
}

void DropListClass::Collapse() {
  if (IsDropped) {
    if (List.list() != nullptr) {
      List.list()->Remove(List);
    }
    IsDropped = false;
  }
}

void DropListClass::SetPosition(const base::Point position) {
  game::EditField::SetPosition(position);
  List.SetPosition(
      base::Point{position.x(), position.y() + DropButton.height()});
  DropButton.SetPosition(base::Point{position.x() + width(), position.y()});
}

void DropListClass::Set_Selected_Index(const char* text) {
  if (text) {
    for (int index = 0; index < Count(); index++) {
      if (absl::EqualsIgnoreCase(text, List.Item(index))) {
        Set_Selected_Index(index);
        break;
      }
    }
  }
}

void DropListClass::FlagToRedraw() {
  if (IsDropped) {
    List.FlagToRedraw();
  }
  game::EditField::FlagToRedraw();
}

}  // namespace ra
